#!/bin/bash
# Scans seeds at map size 512 for the witnesses the headless check's worlds
# need (gdext/cmake/headless_check.cmake, gdext/README.md "Headless check"),
# so that the check worlds can be re-picked after a generator change.
#
# usage: gdext/scripts/scan_check_worlds.sh <worldgen-cli> <data dir> <first seed> <last seed> <out dir> [jobs]
#
# Prints one line per seed, ascending: the seed, then the witness words it
# has, then "|" and the order stats. Witnesses:
#   MAIN      every requirement of the real world (step 2 of the script)
#   library   a library line in [sites] (M12)
#   DEPTHS    deep_sealed and warrens_delved above 0 (M13 to M15)
#   PANTHEON  shrine, temple, hidden sanctum and an ended temple (M16 to M18)
#   hidden faithchg refuge vassal   G0, G1, G2, V0
#   exile watch seatlost chapter    O1, O2, O3, O4 (orders: O0)
#   battle decisive                 O5 (FA-04a: a battle citing an order; a decisive order_fought)
#   battle_order                    O6 (FA-05: a battle with an `order` participant: a
#                                   battle line whose refs hold order=fa<id>)
#   tower_ended                     M24 (FA-05: a kind 4 site with an ending in [sites])
#   road                            R0 (P6-02: a land road open at the present, a route
#                                   line of [roads] ending "; open")
#   landfall pass_improved          R1, R2 (P6-02: a landfall or pass_improved chronicle line)
#   sea_route                       a sea route line in [roads] (P6-02)
#   harbour                         M25 (P6-02: a harbour line of [roads] still open at E)
#   trail                           R3 (P6-03: a trail that ends; world report [routes]:
#                                   trails above the trails of open_at_end)
#   sea_route_drawn                 R4 (P6-03: sea_routes above 0, a row of kind 4)
#   old_road                        R5 (P6-03: roads above the roads of open_at_end)
#   bridge tier2                    P6-03: bridges above 0; a road of trace 2 (the third
#                                   count of roads_by_trace)
#   battlefield barrow grave      P6-04 S0, S2 (world report [derived_sites]: battlefields,
#                                 barrows, graves above 0)
#   tomb_ruler tomb_caster        S1 (tombs = <all>/<of rulers>/<of casters>)
#   dungeon_<origin>              S3 (dungeons_by_origin: tomb, mine, fortress, sanctum, lair)
#   monster_inhabitant horror_awake horror_sealed cult_inhabitant
#                                 S3 (dungeon_inhabitants: types 1, 2, 3 and 4 above 0)
#   burial_ground                 S1 (r3: burial_grounds = <grounds>/<largest>, largest >= 2)
#   restless_dead                 S4 (r3: the sixth count of dungeon_inhabitants above 0)
#   mark_<kind>                   P6-05 L0 to L3 (world report [land_marks] by_kind above 0 for
#                                 battlefield plague famine sacked ruin ravaged refuge corrupted)
#   mark_region_ravage mark_region_deep   L2 (region_marks: of kind 6, of kind 8 above 0)
#   mark_blight mark_dark_sanctum mark_relic   L1 and the corrupted woods (by_source M11, M13, M15)
#   site_group                    S5 (a group of SITE_GROUP_MIN (7) or more battlefields, barrows
#                                 and graves within SITE_GROUP_RADIUS (6) of its seed at E,
#                                 from table derived_site by the greedy rule of P6-05 15.1;
#                                 site_group:<largest> gives the largest group)
#   burial_offset                 S6 (a ruler's tomb within BURIAL_CLEAR (8) cells of its
#                                 settlement, Chebyshev, from derived_site and settlement)
#   den carried                   P6-04a S7, S8 (a derived_site of kind 16; an event_site row of
#                                 link 4, an artifact carried to a lair)
#   tenant_beasts tenant_drawn    S7 (a dungeon of inhabitant type 6 or 7)
#   fallen_temple                 S9 (a dungeon row of a history site of kind 6)
#   goal_item goal_cache          S9 (a dungeon of goal type 5 or 6)
#   book_tomb book_guild book_lore_temple book_sanctum book_remnant
#                                 P6-06 C0 (a spellbook row of place 2, 3, 4, 5 or 6)
#   book_plundered                C3 (a spellbook row of state 3, plundered to a capital)
#   book_left_ruin                C4 (P6-06a 4.1: a spellbook row of state 2 whose site belongs to
#                                 a ruined settlement)
#   hook_<key>                    P6-07 Q4 (a quest_hook row of the template <key>, one word per
#                                 template present, in template order)
#   mixed_plan two_kit_plan walled   P6-08 U3 (world report [plans]: mixed, two_kit and walled
#                                 above 0)
#   access_lane tunnel recentred  P6-08b 20 (world report [plans]: access_lanes, tunnels and
#                                 recentred above 0)
#   veiled gate_only trunk_ring below_lots great_building chapter_house mine_head tower terrace
#   old_seat arc governing_house guild_hall shop_row hill_hold mountain_hold
#                                 P6-08c U8 to U16 (from tables site_plan and plan_part: a plan
#                                 with veil above 0, form 2, a part of kind 14, a lot row whose
#                                 ref is a tunnel, plot uses 30, 29, 28, a part of kind 15 or 13,
#                                 plot use 27, a street of use 7, plot uses 31 and 32, a lot row
#                                 of width 1, form 1 and form 2)
#   link steep_plan               P6-08c r5 U17 (a street of use 8, the link of a moved plan; a
#                                 plan with sliver 2)
#   chronicle_left chronicle_plundered chronicle_carried
#                                 Q3 (a chronicle row of state 2, 3 or 4)
#   mood_corrupted mood_enchanted mood_hallowed fae_wood focus_ring focus_grove focus_spring blight_core
#                                 P6-08a MD0 to MD2 (land_mood rows of mood 1 to 3, of source 8,
#                                 13, 14, 15, and of source 1 with a core)
#   creature_tenant creature_successor creature_haunt creature_wild creature_crossing
#   creature_gentle creature_floor
#                                 CR0 to CR3 (creature_place rows of role 1 to 5, of a kind with
#                                 temper wary or friendly, of floor 1)
#   kind_griffin kind_hag kind_hydra kind_lake_serpent moved maimed wasting
#                                 P6-09a N0 to N2 (a monster row of the kind; a monster_moved
#                                 event; a monster_driven_off with maimed 1; a monster_raid
#                                 with curse above 0)
#   matter_<key> lesser_<key> matter_floor great_tied great_free great_heart
#                                 P6-09b GM-V0 to GM-V3 (the kind of matter 1, of the thirteen
#                                 keys of matter_kind; the kinds of the lesser matters; matter 1
#                                 with floor above 0; a matter_dungeon row of matter 1, of
#                                 matter 0, of matter 1 with tie 1)
#   ferry                         R6 (P6-06a 2.9: world report [routes] ferries above 0; with the
#                                 shipped data no world has one, so scan with the data root
#                                 worldgen/tests/data/ferry)
# World files and reports go to <out dir>/s<seed>/ (the world file is
# deleted after its reports are read). Never writes into the source tree.
set -u
CLI=$1; DATA=$2; FIRST=$3; LAST=$4; OUT=$5; JOBS=${6:-4}
mkdir -p "$OUT"
one() {
  s=$1; d=$OUT/s$s; mkdir -p "$d"
  "$CLI" generate --seed "$s" --map-size 512 --data "$DATA" --out "$d/world.db" --force >/dev/null 2>&1 || { echo "$s generate-failed"; return; }
  "$CLI" report --db "$d/world.db" --history --level full --out "$d/h.txt" --force >/dev/null 2>&1
  "$CLI" report --db "$d/world.db" --out "$d/w.txt" --force >/dev/null 2>&1
  passes=$(sed -n 's/^passes = //p' "$d/w.txt" | head -1)
  # P6-05 15.1, 15.2: groups and burial grounds near their town, from the tables.
  derived=$(python3 -I - "$d/world.db" <<'PY'
import sqlite3, sys
db = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True)
rows = db.execute("SELECT id, kind, x, y, settlement FROM derived_site ORDER BY id").fetchall()
S = [r for r in rows if r[1] in (11, 12, 14)]
free = {r[0] for r in S}
largest = 0
for s in S:
    if s[0] not in free:
        continue
    g = [t for t in S if t[0] in free and max(abs(t[2] - s[2]), abs(t[3] - s[3])) <= 6]
    if len(g) >= 7:
        largest = max(largest, len(g))
        for t in g:
            free.discard(t[0])
towns = dict((r[0], (r[1], r[2])) for r in db.execute("SELECT id, x, y FROM settlement"))
near = 0
for r in rows:
    if r[1] == 13 and r[4] in towns:
        tx, ty = towns[r[4]]
        if max(abs(r[2] - tx), abs(r[3] - ty)) < 8:
            near += 1
words = []
if db.execute("SELECT count(*) FROM derived_site WHERE kind = 16").fetchone()[0]:
    words.append("den")
if db.execute("SELECT count(*) FROM event_site WHERE link = 4").fetchone()[0]:
    words.append("carried")
for t, w in ((6, "tenant_beasts"), (7, "tenant_drawn")):
    if db.execute("SELECT count(*) FROM dungeon WHERE inhabitant_type = ?", (t,)).fetchone()[0]:
        words.append(w)
if db.execute("SELECT count(*) FROM dungeon d JOIN site s ON s.id = d.site WHERE s.kind = 6").fetchone()[0]:
    words.append("fallen_temple")
for g, w in ((5, "goal_item"), (6, "goal_cache")):
    if db.execute("SELECT count(*) FROM dungeon WHERE goal_type = ?", (g,)).fetchone()[0]:
        words.append(w)
for p, w in ((2, "book_tomb"), (3, "book_guild"), (4, "book_lore_temple"), (5, "book_sanctum"), (6, "book_remnant")):
    if db.execute("SELECT count(*) FROM spellbook WHERE place = ?", (p,)).fetchone()[0]:
        words.append(w)
if db.execute("SELECT count(*) FROM spellbook WHERE state = 3").fetchone()[0]:
    words.append("book_plundered")
if db.execute("SELECT count(*) FROM spellbook b JOIN site s ON s.id = b.site JOIN settlement t ON t.id = s.settlement "
              "WHERE b.state = 2 AND t.status IN (3, 4)").fetchone()[0]:
    words.append("book_left_ruin")
# P6-07 14: a quest_hook row of each template (Q4), chronicles left,
# plundered and carried (states 2 to 4; Q3).
for (key,) in db.execute("SELECT t.key FROM quest_template t WHERE EXISTS "
                         "(SELECT 1 FROM quest_hook h WHERE h.template = t.id) ORDER BY t.id"):
    words.append("hook_" + key)
# P6-08c 20: the plan witnesses of U8 to U16.
def plan_has(sql):
    return db.execute(sql).fetchone()[0] > 0
for sql, w in (("SELECT count(*) FROM site_plan WHERE veil > 0", "veiled"),
               ("SELECT count(*) FROM site_plan WHERE form = 2", "gate_only"),
               ("SELECT count(*) FROM plan_part WHERE kind = 14", "trunk_ring"),
               ("SELECT count(*) FROM plan_part l JOIN plan_part t ON t.plan = l.plan AND t.seq = l.ref "
                "WHERE l.kind = 12 AND t.kind = 11", "below_lots"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 30", "great_building"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 29", "chapter_house"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 28", "mine_head"),
               ("SELECT count(*) FROM plan_part WHERE kind = 15", "tower"),
               ("SELECT count(*) FROM plan_part WHERE kind = 13", "terrace"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 27", "old_seat"),
               ("SELECT count(*) FROM plan_part WHERE kind = 5 AND use = 7", "arc"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 31", "governing_house"),
               ("SELECT count(*) FROM plan_part WHERE kind = 7 AND use = 32", "guild_hall"),
               ("SELECT count(*) FROM plan_part WHERE kind = 12 AND width = 1", "shop_row"),
               ("SELECT count(*) FROM site_plan WHERE form = 1", "hill_hold"),
               ("SELECT count(*) FROM site_plan WHERE form = 2", "mountain_hold"),
               ("SELECT count(*) FROM plan_part WHERE kind = 5 AND use = 8", "link"),
               ("SELECT count(*) FROM site_plan WHERE sliver = 2", "steep_plan")):
    if plan_has(sql):
        words.append(w)
for st, w in ((2, "chronicle_left"), (3, "chronicle_plundered"), (4, "chronicle_carried")):
    if db.execute("SELECT count(*) FROM chronicle WHERE state = ?", (st,)).fetchone()[0]:
        words.append(w)
# P6-08a 19: land moods and creatures of place (MD0 to MD2, CR0 to CR3).
def has(sql, *a):
    try:
        return db.execute(sql, a).fetchone()[0] > 0
    except sqlite3.Error:
        return False
for m, w in ((1, "mood_corrupted"), (2, "mood_enchanted"), (3, "mood_hallowed")):
    if has("SELECT count(*) FROM land_mood WHERE mood = ?", m):
        words.append(w)
if has("SELECT count(*) FROM land_mood WHERE source = 8"):
    words.append("fae_wood")
for s, w in ((13, "focus_ring"), (14, "focus_grove"), (15, "focus_spring")):
    if has("SELECT count(*) FROM land_mood WHERE source = ?", s):
        words.append(w)
if has("SELECT count(*) FROM land_mood WHERE source = 1 AND core > 0"):
    words.append("blight_core")
for r, w in ((1, "tenant"), (2, "successor"), (3, "haunt"), (4, "wild"), (5, "crossing")):
    if has("SELECT count(*) FROM creature_place WHERE role = ?", r):
        words.append("creature_" + w)
if has("SELECT count(*) FROM creature_place p JOIN creature_kind k ON k.id = p.kind WHERE k.temper IN (2, 3)"):
    words.append("creature_gentle")
if has("SELECT count(*) FROM creature_place WHERE floor = 1"):
    words.append("creature_floor")
# P6-09a 15: the new kinds, a move, a maiming and a wasting (N0 to N2).
for k in ("griffin", "hag", "hydra", "lake_serpent"):
    if has("SELECT count(*) FROM monster m JOIN monster_kind k ON k.id = m.kind WHERE k.key = ?", k):
        words.append("kind_" + k)
if has("SELECT count(*) FROM event e JOIN event_kind k ON k.id = e.kind WHERE k.key = 'monster_moved'"):
    words.append("moved")
for kind, key, w in (("monster_driven_off", "maimed", "maimed"), ("monster_raid", "curse", "wasting")):
    if has("SELECT count(*) FROM event e JOIN event_kind k ON k.id = e.kind AND k.key = ? "
           "JOIN event_kind_value kv ON kv.kind = e.kind AND kv.key = ? "
           "JOIN event_value v ON v.event = e.id AND v.seq = kv.seq WHERE v.value > 0", kind, key):
        words.append(w)
# P6-09b 18: the great matter's kind, the lesser matters' kinds, the floor and
# the great dungeons' ties (GM-V0 to GM-V3).
try:
    for (key,) in db.execute("SELECT k.key FROM matter m JOIN matter_kind k ON k.id = m.kind WHERE m.id = 1"):
        words.append("matter_" + key)
    for (key,) in db.execute("SELECT DISTINCT k.key FROM matter m JOIN matter_kind k ON k.id = m.kind "
                              "WHERE m.id > 1 ORDER BY k.id"):
        words.append("lesser_" + key)
    if has("SELECT count(*) FROM matter WHERE id = 1 AND floor > 0"):
        words.append("matter_floor")
    if has("SELECT count(*) FROM matter_dungeon WHERE matter = 1"):
        words.append("great_tied")
    if has("SELECT count(*) FROM matter_dungeon WHERE matter = 0"):
        words.append("great_free")
    if has("SELECT count(*) FROM matter_dungeon WHERE matter = 1 AND tie = 1"):
        words.append("great_heart")
except sqlite3.OperationalError:
    pass  # a world before schema 37
print(largest, near, *words)
PY
)
  rm -f "$d/world.db"
  r=$d/h.txt; f=""
  has() { grep -qE "$1" "$r"; }
  st() { sed -n "s/^$1 = //p" "$r" | head -1; }
  main=1
  for k in civilizations_ended events_region_ceded settlements_ruined wars guilds_driven_out guild_houses_moved guild_returns; do
    has "^$k = [1-9]" || main=0
  done
  for p in "^[0-9]+(-[0-9]+)? e[0-9]+ tower_founded/" "^[0-9]+(-[0-9]+)? e[0-9]+ mine_opened/" \
           "^  ar[0-9]+ .*; kept by " "^  ar[0-9]+ .*; borne by " "^  ar[0-9]+ .*; (in the hoard of|lost in|buried with|at si[0-9]+) " \
           ", then (war|claim|betrayal|expulsion|suppression|exile) e[0-9]+" "cast out by f[0-9]+ " "^orders_at_end = [1-9]"; do
    has "$p" || main=0
  done
  has "^[0-9]+(-[0-9]+)? e[0-9]+ ruin_faded/" && main=0
  [ "${passes:-0}" -ge 1 ] 2>/dev/null || main=0
  [ $main = 1 ] && f="$f MAIN"
  has "^  si[0-9]+ .*: library in " && f="$f library"
  has "^deep_sealed = [1-9]" && has "^warrens_delved = [1-9]" && f="$f DEPTHS"
  has "^  si[0-9]+ [^:]*: shrine in " && has "^  si[0-9]+ [^:]*: temple of " && has "^  si[0-9]+ [^:]*: sanctum of the hidden cult" &&
    has "^  si[0-9]+ [^:]*: temple of .*(abandoned|suppressed)" && f="$f PANTHEON"
  has "^hidden_presences_at_end = [1-9]" && f="$f hidden"
  has "^faiths_changed = [1-9]" && f="$f faithchg"
  has "^  si[0-9]+ [^:]*: refuge of the faithful of " && f="$f refuge"
  has "^vassal_bonds_at_end = [1-9]" && f="$f vassal"
  has "^order_fates = [0-9]+/[1-9]" && f="$f exile"
  has "^orders_at_end = [0-9]+/[0-9]+/[1-9]" && f="$f watch"
  has "^order_seats_lost = ([1-9]|[0-9]+/[1-9])" && f="$f seatlost"
  has "^order_chapters_opened = [1-9]" && f="$f chapter"
  has "^battles_citing_orders = [1-9]" && f="$f battle"
  has "^orders_fought_decisive = [1-9]" && f="$f decisive"
  has "^[0-9]+(-[0-9]+)? e[0-9]+ (battle|battle_at_pass|allied_battle|battle_led)/.*[{ ]order=fa[0-9]" && f="$f battle_order"
  has "^  si[0-9]+ [^:]*: (tower|library) in .*; ended " && f="$f tower_ended"
  has "^  e[0-9]+ [0-9]+ road s[0-9]+ .*; open(;|$)" && f="$f road"
  has "^[0-9]+(-[0-9]+)? e[0-9]+(, e[0-9]+)* landfall/" && f="$f landfall"
  has "^[0-9]+(-[0-9]+)? e[0-9]+(, e[0-9]+)* pass_improved/" && f="$f pass_improved"
  has "^  e[0-9]+ [0-9]+ sea route s[0-9]+ " && f="$f sea_route"
  has "^  si[0-9]+ [^:]*: harbour of c[0-9]+ .*\(open\)" && f="$f harbour"
  wv() { sed -n "s/^$1 = //p" "$d/w.txt" | head -1; }
  open=$(wv open_at_end); open=${open:-0/0/0}
  roads=$(wv roads); trails=$(wv trails); seas=$(wv sea_routes); bridges=$(wv bridges); by=$(wv roads_by_trace)
  [ "${trails:-0}" -gt "$(echo "$open" | cut -d/ -f2)" ] 2>/dev/null && f="$f trail"
  [ "${seas:-0}" -gt 0 ] 2>/dev/null && f="$f sea_route_drawn"
  [ "${roads:-0}" -gt "$(echo "$open" | cut -d/ -f1)" ] 2>/dev/null && f="$f old_road"
  [ "${bridges:-0}" -gt 0 ] 2>/dev/null && f="$f bridge"
  [ "$(echo "${by:-0/0/0/0}" | cut -d/ -f3)" -gt 0 ] 2>/dev/null && f="$f tier2"
  [ "$(wv ferries)" -gt 0 ] 2>/dev/null && f="$f ferry"
  [ "$(wv battlefields)" -gt 0 ] 2>/dev/null && f="$f battlefield"
  [ "$(wv barrows)" -gt 0 ] 2>/dev/null && f="$f barrow"
  tombs=$(wv tombs); tombs=${tombs:-0/0/0}
  [ "$(echo "$tombs" | cut -d/ -f2)" -gt 0 ] 2>/dev/null && f="$f tomb_ruler"
  [ "$(echo "$tombs" | cut -d/ -f3)" -gt 0 ] 2>/dev/null && f="$f tomb_caster"
  [ "$(wv graves)" -gt 0 ] 2>/dev/null && f="$f grave"
  origins=$(wv dungeons_by_origin); origins=${origins:-0/0/0/0/0}; k=1
  for o in tomb mine fortress sanctum lair; do
    [ "$(echo "$origins" | cut -d/ -f$k)" -gt 0 ] 2>/dev/null && f="$f dungeon_$o"; k=$((k + 1))
  done
  grounds=$(wv burial_grounds); grounds=${grounds:-0/0}
  [ "$(echo "$grounds" | cut -d/ -f2)" -ge 2 ] 2>/dev/null && f="$f burial_ground"
  inh=$(wv dungeon_inhabitants); inh=${inh:-0/0/0/0/0/0}; k=2
  for o in monster_inhabitant horror_awake horror_sealed cult_inhabitant restless_dead; do
    [ "$(echo "$inh" | cut -d/ -f$k)" -gt 0 ] 2>/dev/null && f="$f $o"; k=$((k + 1))
  done
  lm() { wv "$1" | cut -d/ -f"$2"; }
  k=1
  for o in battlefield plague famine sacked ruin ravaged refuge corrupted; do
    [ "$(lm by_kind $k)" -gt 0 ] 2>/dev/null && f="$f mark_$o"; k=$((k + 1))
  done
  [ "$(lm region_marks 2)" -gt 0 ] 2>/dev/null && f="$f mark_region_ravage"
  [ "$(lm region_marks 3)" -gt 0 ] 2>/dev/null && f="$f mark_region_deep"
  [ "$(lm by_source 11)" -gt 0 ] 2>/dev/null && f="$f mark_blight"
  [ "$(lm by_source 13)" -gt 0 ] 2>/dev/null && f="$f mark_dark_sanctum"
  [ "$(lm by_source 15)" -gt 0 ] 2>/dev/null && f="$f mark_relic"
  [ "$(wv mixed)" -gt 0 ] 2>/dev/null && f="$f mixed_plan"
  [ "$(wv two_kit)" -gt 0 ] 2>/dev/null && f="$f two_kit_plan"
  [ "$(wv walled)" -gt 0 ] 2>/dev/null && f="$f walled"
  [ "$(wv access_lanes)" -gt 0 ] 2>/dev/null && f="$f access_lane"
  [ "$(wv tunnels)" -gt 0 ] 2>/dev/null && f="$f tunnel"
  [ "$(wv recentred)" -gt 0 ] 2>/dev/null && f="$f recentred"
  set -- $derived
  [ "${1:-0}" -ge 7 ] 2>/dev/null && f="$f site_group:$1"
  [ "${2:-0}" -gt 0 ] 2>/dev/null && f="$f burial_offset"
  shift 2 2>/dev/null && for w in "$@"; do f="$f $w"; done
  echo "$s$f | passes ${passes:-?} orders_at_end $(st orders_at_end) order_fates $(st order_fates) order_seats_lost $(st order_seats_lost)"
}
export -f one; export CLI DATA OUT
seq "$FIRST" "$LAST" | xargs -P "$JOBS" -I{} bash -c 'one {}' | sort -n
