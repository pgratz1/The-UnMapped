#!/usr/bin/env python3
"""P6-09a identity golden recorder (spec docs/specs/p6-09a-named-monsters.md, section 16; step 1 of 20.2).

Records worldgen/tests/golden/p6-09a-identity.txt from a worldgen-cli of generator 0.60.0, before the stage changes
any rule: for shipped seeds 0, 1 and 42 at 512 and 0 and 7 at 1024, every `hash --detail` line. The file is a record
of 0.60.0 and is never recorded again from a later generator; the recorder refuses any other version.

    python3 -B worldgen/tests/reference/p6_09a_identity.py record --cli PATH [--out DIR] [--keep]
    python3 -B worldgen/tests/reference/p6_09a_identity.py check  --cli PATH [--out DIR] [--keep] [--data ROOT]

--cli   a worldgen-cli built from 0.60.0 (required: no default, so that a later build is never picked up by accident)
--out   scratch directory for the worlds (default: ~/.cache/the-unmapped/out/p6-09a/identity; never the source tree)
--keep  keep the world files (default: deleted after hashing)
--data  the data root (default: game/data of this checkout; once the stage has changed the shipped data, `check`
        needs the data of 0.60.0, for example `git archive 3dd974bb game/data` unpacked outside the source tree)

Lines: `<case> <hash --detail line>`, cases in the order below, the detail lines in the tool's own order.
After the header, comment lines `# report <case> <world|history-summary|history-full> <sha256>` hold the SHA-256 of
the three 0.60.0 reports of each world (`report --db W`, `report --db W --history --level summary|full`, the bytes
the tool prints), by lead ruling L-A16, so that I-2's comparison of history reports rests on this file and not on a
kept folder. They are comments so that the readers of the detail lines (which count them) skip them.
Uses of the lines (spec 16): I-2 and I-3 compare all but `file`, `schema`, `table meta`, `table event_kind`,
`table event_kind_role` and `table event_kind_value`; I-1 compares the lines of the tables and layers it lists.
Python 3, standard library only.
"""
import hashlib
import os
import subprocess
import sys

VERSION = "0.60.0"
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
GOLDEN = os.path.join(REPO, "worldgen", "tests", "golden", "p6-09a-identity.txt")
DATA = os.path.join(REPO, "game", "data")
DEFAULT_OUT = os.path.join(os.path.expanduser("~"), ".cache", "the-unmapped", "out", "p6-09a", "identity")
CASES = ((0, 512), (1, 512), (42, 512), (0, 1024), (7, 1024))       # spec 16

HEADER = (
    "# P6-09a identity golden (spec 16; 20.2 step 1): recorded from generator %s (schema %%s), shipped data,\n"
    "# by worldgen/tests/reference/p6_09a_identity.py before the stage changes any rule; it is never re-recorded.\n"
    "# Lines: <case> <hash --detail line>, every line of `worldgen-cli hash --db <world> --detail`, for seeds 0, 1 and\n"
    "# 42 at 512 and 0 and 7 at 1024 (`generate --seed S --map-size N --data game/data`, default settings).\n"
    "# I-2 and I-3 compare all lines but file, schema, table meta, table event_kind, table event_kind_role and\n"
    "# table event_kind_value; I-1 compares the lines of the tables and layers named in spec 16.\n"
    "# Lead ruling L-A16: the `# report` lines below are the SHA-256 of the 0.60.0 reports of the five worlds\n"
    "# (`report --db W`, `report --db W --history --level summary`, `--level full`), which I-2 also compares.\n" % VERSION)
REPORTS = (("world", ()), ("history-summary", ("--history", "--level", "summary")),
           ("history-full", ("--history", "--level", "full")))


def run(cmd):
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def run_bytes(cmd):
    return subprocess.run(cmd, check=True, capture_output=True).stdout


def golden_text(cli, out, keep, data=DATA):
    version = run([cli, "--version"]).strip()
    if VERSION not in version.split():
        sys.exit("p6_09a_identity: %s reports '%s'; the golden is a record of %s only" % (cli, version, VERSION))
    if os.path.commonpath([os.path.abspath(out), REPO]) == REPO:
        sys.exit("p6_09a_identity: --out must lie outside the source tree")
    os.makedirs(out, exist_ok=True)
    lines, reports, schema = [], [], "?"
    for seed, size in CASES:
        case = "shipped-%d-%d" % (seed, size)
        db = os.path.join(out, case + ".db")
        if os.path.exists(db):
            os.remove(db)
        run([cli, "generate", "--seed", str(seed), "--map-size", str(size), "--data", data, "--out", db])
        detail = run([cli, "hash", "--db", db, "--detail"])
        if "\r" in detail:
            sys.exit("p6_09a_identity: carriage return in hash output")
        for ln in detail.splitlines():
            lines.append("%s %s" % (case, ln))
        for name, args in REPORTS:
            text = run_bytes([cli, "report", "--db", db] + list(args))
            if b"\r" in text:
                sys.exit("p6_09a_identity: carriage return in a report")
            reports.append("# report %s %s %s" % (case, name, hashlib.sha256(text).hexdigest()))
        schema = _schema(db)
        if not keep:
            os.remove(db)
    return HEADER % schema + "\n".join(reports) + "\n" + "\n".join(lines) + "\n"


def _schema(db):
    import sqlite3
    con = sqlite3.connect("file:%s?mode=ro" % db, uri=True)
    try:
        row = con.execute("select value from meta where key = 'schema_version'").fetchone()
        return row[0] if row else "?"
    finally:
        con.close()


def main(argv):
    if len(argv) < 2 or argv[1] not in ("record", "check") or "--cli" not in argv:
        sys.exit(__doc__)

    def opt(name, default=None):
        return argv[argv.index(name) + 1] if name in argv else default

    text = golden_text(opt("--cli"), opt("--out", DEFAULT_OUT), "--keep" in argv, opt("--data", DATA))
    if argv[1] == "check":
        with open(GOLDEN, "r", encoding="ascii", newline="") as f:
            have = f.read()
        if have != text:
            sys.exit("p6_09a_identity: %s differs from this build's output" % GOLDEN)
        print("p6_09a_identity: %s matches (%d lines)" % (GOLDEN, text.count("\n")))
        return 0
    with open(GOLDEN, "w", encoding="ascii", newline="\n") as f:
        f.write(text)
    print("p6_09a_identity: wrote %s (%d lines)" % (GOLDEN, text.count("\n")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
