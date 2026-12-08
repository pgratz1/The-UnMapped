#!/usr/bin/env python3
"""Writes worldgen/tests/data/history-report/h22-v13.toml (P5-11a 16 item 7, format v13, schema 15) and its expected
lines h22-v13.expected.txt, and prints what the fixture shows.

  python3 -B worldgen/tests/reference/p5_11a_h22_fixture.py [--quick]

H22 is made from H21 by this script: H21's shape (p5_11_h21_fixture.dump, p5_08_h20_fixture's letters) with the 0.32.0
rules and the artifacts-small-a tuning (artifacts-small with cast_out_permille 500 for every role, cast_max_permille
1000 and corrupt_ruler_sack_permille 1000: both outcomes of the sight test and C3 occur). The candidate run that shows
the most of 16 item 7's features is chosen; the features it lacks are printed (and named in the tests notes).

The expected file holds, one per line, `<level> <line>`: a line the v13 report of H22 must contain at that level, cut
from p3_report_reference.py's v13 report of the fixture (V13; the reference's rows, never C++ output): the header, the
[artifacts] block, the grouped chronicle lines, the realm lines `artifacts:`, the [figures] lines with a reign tag of
a corrupted temper or a deed `corrupted by` or `cast out`, the chronicle lines of every event 119 and of one event 111
of each gift, the chronicle lines of events before a figure's epithet_event that name it, and the ten [stats] lines
of 8.7.
"""
import os
import re
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, _HERE)

import p3_engine_reference as pe  # noqa: E402
import p5_08_h20_fixture as h20  # noqa: E402
import p5_11_artifacts_reference as p511  # noqa: E402
import p5_11_h21_fixture as h21  # noqa: E402
import p5_11a_followups_reference as p511a  # noqa: E402

NAME = "h22-v13"
OUT = os.path.join(pe.REPO, "worldgen", "tests", "data", "history-report", NAME + ".toml")
EXPECTED = os.path.join(pe.REPO, "worldgen", "tests", "data", "history-report", NAME + ".expected.txt")
FEATURES = ("cast out ruler", "cast out bearer", "C3 sack", "taken x3", "group taken", "group hoarded",
            "group recovered", "non-group same year", "rank 0", "rank 1", "rank 2", "rank 3", "rank 4", "rank 5",
            "rank 6", "realm one", "realm x5", "realm cast out", "reign tag x2", "gift 1", "gift 2", "gift 3",
            "epithet before", "ruler named by the casting-out")


def marker_groups(res, inp):
    """Same-year runs of kinds 112, 114, 115 (consecutive in event order) by their sentences with the artifact span
    replaced (8.3), from the replay's rows: {kind: [run lengths]} and whether a same-year run of one kind holds two
    sentences."""
    view = pe.view_from_rows(res, [(r["id"], r["name"]) for r in inp.regions], inp.races, inp.gods)
    kid = {k[1]: k[0] for k in res["event_kind"]}
    arts = {a[0]: a for a in res["artifact"]}
    kinds = {k[0]: k for k in res["artifact_kind"]}
    runs, mixed = {}, False
    evs = res["event"]
    i = 0
    while i < len(evs):
        e = evs[i]
        key = next((k for k in p511a.GROUP_KINDS if kid.get(k) == e[3]), None)
        if key is None:
            i += 1
            continue
        def mark(x):
            links = []
            t = pe.render(view, x[0], links)
            for st, _ln, typ, a in links:
                if typ == 10:
                    span = t[st:st + _ln] + ", " + pe.artifact_kind_form(kinds[arts[a][2]][3], arts[a][12])
                    return t[:st] + "#" + t[st + len(span):]
            return t
        m = mark(e)
        j = i + 1
        while j < len(evs) and evs[j][3] == e[3] and evs[j][1] == e[1] and evs[j][4] == e[4]:
            if mark(evs[j]) != m:
                mixed = True
                break
            j += 1
        runs.setdefault(key, []).append(j - i)
        i = j
    return runs, mixed


def features(res, inp):
    r = p511.R(res)
    seen = set()
    for e in r.of(p511a.K119):
        seen.add("cast out ruler" if r.val(e, "role") == 1 else "cast out bearer")
    for q in r.rel:
        if q[4] == "ruled" and r.key(q[7]) == p511a.K119:
            seen.add("ruler named by the casting-out")
    st = dict(p511a.stats_of_tables(res))
    if st["sacks_by_corrupted_rulers"]:
        seen.add("C3 sack")
    runs, mixed = marker_groups(res, inp)
    for key, word in (("artifact_taken", "taken"), ("artifact_hoarded", "hoarded"), ("artifact_recovered", "recovered")):
        if any(n >= 2 for n in runs.get(key, [])):
            seen.add("group " + word)
    if any(n >= 3 for n in runs.get("artifact_taken", [])):
        seen.add("taken x3")
    if mixed:
        seen.add("non-group same year")
    for a in r.arts.values():
        seen.add("rank %d" % p511a.rank_of(r, a)[0])
    per = {}
    for k in p511.CORRUPT_KEYS:
        for e in r.of(k):
            key = (r.one(e, "civilization"), r.one(e, "artifact"))
            per[key] = per.get(key, 0) + 1
    if any(n == 1 for n in per.values()):
        seen.add("realm one")
    if any(n >= 5 for n in per.values()):
        seen.add("realm x5")
    if r.of(p511a.K119):
        seen.add("realm cast out")
    for f, x in r.fig.items():
        if x[3] == 1 and p511a.reign_tag(res, f).count(" from ") >= 2:
            seen.add("reign tag x2")
    for e in r.of("artifact_made"):
        seen.add("gift %d" % r.val(e, "gift"))
    ep = p511a.epithet_events(r)
    for e in res["event_participant"]:
        if e[3] == 6 and e[4] in ep and e[0] < ep[e[4]]:
            seen.add("epithet before")
            break
    return {f for f in FEATURES if f in seen}


def candidates(quick=False):
    p511a.use()
    dat = p511a.artifacts_small_a_data()
    out = []
    for seed in (p511a.FIXTURE_SEEDS[:2] if quick else p511a.FIXTURE_SEEDS):
        res, inp = p511.run_case(seed, dat)
        out.append(("artifacts-small-a stress-%d" % seed, res, inp))
    return out


def dump(label, res, inp):
    text = h21.dump(label, res, inp)
    text = text.replace("# P5-11 16 item 10: H21 (format v12, schema 15). Generated by p5_11_h21_fixture.py from the "
                        "reference's replay",
                        "# P5-11a 16 item 7: H22 (format v13, schema 15). Generated by p5_11a_h22_fixture.py from the "
                        "reference's replay")
    return text.replace("the 0.31.0 catalogue and templates (8.1, 8.2)",
                        "the 0.32.0 catalogue and templates (P5-11a 6.3, 10)")


def expected(res, inp):
    import p3_report_reference as prr
    prr.use_version(p511a.VERSION)
    w = prr.load_world(prr.fixture_db(NAME))
    out = []
    r = p511.R(res)
    ep = p511a.epithet_events(r)
    k119 = set(r.of(p511a.K119))
    gifts = {}
    for e in r.of("artifact_made"):
        gifts.setdefault(r.val(e, "gift"), e)
    named_before = set()
    for p in res["event_participant"]:
        if p[3] == 6 and p[4] in ep and p[0] < ep[p[4]]:
            named_before.add(p[0])
    want_events = k119 | set(gifts.values()) | set(sorted(named_before)[:12])
    for level in ("full", "summary"):
        lines = prr.report(w, level).decode("latin-1").split("\n")
        out.append("%s %s" % (level, lines[0]))
        sec = None
        for ln in lines:
            if ln.startswith("["):
                sec = ln
                continue
            if sec == "[artifacts]":
                out.append("%s %s" % (level, ln))
            elif sec == "[chronicle]":
                m = re.match(r"^\d+(?:-\d+)? e(\d+)(, e\d+)*", ln)
                if m is None:
                    continue
                if m.group(2) or (level == "full" and int(m.group(1)) in want_events):
                    out.append("%s %s" % (level, ln))
            elif sec == "[civilizations]" and ln.startswith("  artifacts: "):
                out.append("%s %s" % (level, ln))
            elif sec == "[figures]" and (re.search(r"(corrupted by|cast out) ar\d+", ln) or
                                         re.search(r", \w+ from \d+[,)]", ln)):
                out.append("%s %s" % (level, ln))
            elif sec == "[stats]" and ln.split(" = ")[0] in p511a.STATS_KEYS:
                out.append("%s %s" % (level, ln))
    return out


def main(argv):
    quick = "--quick" in argv
    cands = candidates(quick)
    scored = [(c, features(c[1], c[2])) for c in cands]
    best, got = max(scored, key=lambda x: (len(x[1]), -len(x[0][1]["event"])))
    label, res, inp = best
    for (lab, rr, _i), fs in scored:
        print("%-36s events %5d features %2d: missing %s" % (lab, len(rr["event"]), len(fs),
                                                            ", ".join(f for f in FEATURES if f not in fs)))
    print("chosen: %s (missing: %s)" % (label, ", ".join(f for f in FEATURES if f not in got) or "none"))
    res, inp = h20.lettered(res, inp)
    import fa_01_vassalage_reference as fa
    res = fa.apply_f3(res)   # FA-01 10 F3 (reader check V13): a death by age cites the founding, not a deed
    res["_end"] = inp.params["span"] - 1
    res["region"] = [(x["id"], x["name"]) for x in inp.regions]
    with open(OUT, "w", newline="\n") as f:
        f.write(dump(label, res, inp))
    lines = expected(res, inp)
    with open(EXPECTED, "w", newline="\n") as f:
        f.write("# P5-11a 16 item 7: lines the v13 report of H22 (h22-v13.toml) must contain, `<level> <line>`; cut by\n"
                "# worldgen/tests/reference/p5_11a_h22_fixture.py from p3_report_reference.py's v13 report of the\n"
                "# fixture (the reference's rows; never C++ output).\n")
        f.write("\n".join(lines) + "\n")
    print("wrote %s (%d events) and %s (%d lines)" % (OUT, len(res["event"]), EXPECTED, len(lines)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
