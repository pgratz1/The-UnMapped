# Banned-construct lint

`determinism_lint.py` scans the world generator (`worldgen/`) and the command
line (`tools/worldgen-cli/`) for constructs that can make output differ by
platform, compiler, standard library or thread count: the bans of spec P0-01
section 4 (`docs/specs/p0-01-deterministic-core.md`, with 4.2 as amended by
section 15) and P1-00 section 8 (`docs/specs/p1-00-geography-overview.md`,
rules D1 to D10). It also reads the SQL text of the database and inspection
code, the project's CMake files for floating-point flags, and the pinned
toml++ configuration. It catches only what can be found mechanically with few
false positives; it does not replace the determinism audit.

Owner: the determinism auditor (`.claude/agents/determinism-auditor.md`).
Python 3 standard library only.

## Running it

From the repository root (`-B` stops Python writing `__pycache__` into the tree):

```
python3 -B tools/lint/determinism_lint.py              # the default scope
python3 -B tools/lint/determinism_lint.py --self-test  # check the lint itself
python3 -B tools/lint/determinism_lint.py --list-rules # rules, where each applies
python3 -B tools/lint/determinism_lint.py PATH ...     # scan given files or directories
```

**Default scope** (no paths):

- every C++ file (`.h .hh .hpp .hxx .c .cc .cpp .cxx .ipp .inl .tpp`) under
  `worldgen/` without `worldgen/tests/`, and under `tools/worldgen-cli/`
  without `tools/worldgen-cli/tests/` (`report` and `hash` text is part of the
  cross-platform contract);
- the project's CMake files: `CMakeLists.txt`, `CMakePresets.json`,
  `extern/CMakeLists.txt`, and every `CMakeLists.txt` and `*.cmake` under
  `cmake/`, `worldgen/`, `tools/` and `gdext/` (not the vendored trees under
  `extern/*/`, not `tools/lint/selftest/`);
- the toml++ configuration check (`toml-config`).

`extern/`, `gdext/` sources, `game/` and the test directories are never C++
scope. Paths given on the command line are scanned as given, with no
exclusions and without the toml++ check; a `CMakeLists.txt`, `*.cmake` or
`CMakePresets.json` given explicitly is read as CMake. On Windows use
`py -3 -B` or `python -B`.

Output is one line per finding, `path:line:col: rule: message`, sorted by
path and line, and a count on standard error. Exit status: 0 clean, 1 findings
(or a self-test failure), 2 usage error. The full default scan takes well
under a second.

## Where rules apply

A file under `worldgen/` is **library** code and a file under
`tools/worldgen-cli/` is **CLI** code. Any other path (an explicit path
elsewhere, a self-test snippet) gets the rules of both, except
`history-sequential-rng`, `history-live-iteration`, `history-held-reference`,
`history-member-held-reference` and `history-local-chance`, which apply to library history code only.

## Rules

Comments, string literals (including raw strings and encoding prefixes) and
character literals are ignored by the code rules; digit separators (`1'000`)
are handled. The header name of an `#include` is checked. Rules marked
**review** flag every use: the reviewer checks it and suppresses it with the
reason it is safe.

### P0-01 section 4

| Rule | Reports | Applies to |
| --- | --- | --- |
| `float-type` | `float`, `double`, `long double`, `__float128`, `_FloatN`, `std::floatN_t`, `std::bfloat16_t` | library, CLI |
| `banned-include` | `#include` of `<cmath>`, `<math.h>`, `<random>`, `<chrono>`, `<ctime>`, `<time.h>`, `<unordered_map>`, `<unordered_set>`, `<locale>`, `<clocale>` | library, CLI |
| `std-math` | `std::sin`, `std::pow`, `std::sqrt`, `std::floor`, ... (every `<cmath>` function, as `std::name(` or `std::name<`) | library, CLI |
| `std-random` | `std::shuffle`, `std::sample`, `std::random_shuffle` (and `std::ranges::` forms), every `<random>` engine and distribution | library, CLI |
| `c-rand` | calls of `rand(`, `srand(`, `std::rand(`, `::rand(` | library, CLI |
| `wall-clock` | calls of `time(`, `clock(`, `timespec_get(`, `gettimeofday(`, `clock_gettime(`; any `std::chrono` | library, CLI |
| `std-hash` | `std::hash` | library, CLI |
| `unordered-container` | `std::unordered_map/set/multimap/multiset` (also `std::pmr::`) | library, CLI |
| `locale` | calls of `setlocale(`; `std::locale`; `.imbue(` / `->imbue(` | library, CLI |
| `ctype` | `#include` of `<cctype>`, `<ctype.h>`, `<cwctype>`, `<wctype.h>`; calls of `isalpha(`, `isdigit(`, `isspace(`, `islower(`, `isupper(`, ... `tolower(`, `toupper(` and the wide forms (`iswalpha(`, `towlower(`, `wctype(`, ...), free, `std::` or `::`. They follow the C locale's `LC_CTYPE`, and a negative `char` (a byte of 0x80 or more where `char` is signed) is undefined behaviour; compare explicit ASCII ranges instead (added by the P3-08 audit) | library, CLI |
| `long-type` | `long`, `unsigned long`, `signed long`, `long int` (not `long long`; `long double` is `float-type`) | library, CLI |
| `wchar-type` | `wchar_t` | library, CLI |
| `wide-int-type` | `__int128`, `__uint128_t`, `_umul128`, `_mul128`, `_udiv128`, `_div128`, `__umulh`, `__mulh` | library and CLI except `worldgen/src/core/wide.cpp` |
| `unstable-sort` | **review**: `std::sort`, `std::partial_sort`, `std::partial_sort_copy`, `std::nth_element`, `std::partition` (and `std::ranges::` forms). Suppress with the reason the order is fully determined | library, CLI |
| `int-abs` | `std::abs(`, `std::labs(`, `std::llabs(`, `std::imaxabs(`, the `::`-qualified forms, and free calls of `labs(`, `llabs(`, `imaxabs(`. Integer abs of the most negative value is undefined, and the integer overloads in the global namespace differ between standard libraries (an `int64` can bind to `int abs(int)`). Unqualified `abs(` is not reported: it is the project's `Fx` abs found by argument-dependent lookup. Added by the P1-01 elevation audit | library, CLI |
| `pointer-order` | `std::map`, `std::set`, `std::multimap`, `std::multiset` (also `std::pmr::`) whose key type is a pointer; `std::less`, `std::greater`, `std::less_equal`, `std::greater_equal`, `std::compare_three_way` of a pointer type; `std::uintptr_t`, `std::intptr_t`. Addresses differ between runs, allocators and platforms, so an order or a key built from them would too; key by an index, an id or the value. Added by the P1-06 regions audit | library, CLI |

### Threads and shared state (P0-01 4.2, P1-00 D6, D8, D9, D10)

| Rule | Reports | Applies to |
| --- | --- | --- |
| `thread` | `std::thread`, `std::jthread`, `std::async`, `std::launch`, `std::packaged_task`, `std::promise`, `std::future`, `std::shared_future`, `std::stop_token`/`stop_source`, `std::execution::`, `#pragma omp`, `pthread_create(`, `CreateThread(`, `_beginthread(ex)(`; `#include` of `<thread>`, `<future>`, `<execution>`, `<stop_token>`, `<omp.h>`, `<pthread.h>` | library and CLI except `worldgen/src/core/parallel.cpp` (its header needs none of it) |
| `shared-state` | `std::atomic*` (`atomic_ref`, `atomic_flag`, ...), `std::memory_order*`, every mutex, lock, condition variable, semaphore, latch and barrier, `std::call_once`/`once_flag`, `_Atomic`, `__atomic_*(`/`__sync_*(` builtins, `_Interlocked*(`; `#include` of `<atomic>`, `<mutex>`, `<shared_mutex>`, `<condition_variable>`, `<semaphore>`, `<latch>`, `<barrier>`, `<stdatomic.h>` | library and CLI except `parallel.cpp` |
| `thread-identity` | `std::this_thread::` (also `sleep_for`, `yield`), `std::thread::id`, `.get_id(`, `thread_local`, `_Thread_local`, `__thread`, `__declspec(thread)`, `pthread_self(`, `GetCurrentThreadId(`, `gettid(` | library and CLI, `parallel.cpp` included |
| `hardware-concurrency` | **review**: `hardware_concurrency`, `_SC_NPROCESSORS_*`, `get_nprocs(`, `GetSystemInfo(`, `GetActiveProcessorCount(`, ... | library (never: the caller supplies the count, D10) and CLI (only the `--threads` default, with a suppression) |
| `packed-bool` | `std::vector<bool>` (also `std::pmr::`), `std::bitset`; `#include <bitset>`. Writing different elements from different blocks is a race on the shared word; use `std::vector<std::uint8_t>`. Added by the P1-01 elevation audit | library, CLI |
| `unordered-reduction` | `std::reduce`, `std::transform_reduce`, `std::inclusive_scan`, `std::exclusive_scan`, `std::transform_inclusive_scan`, `std::transform_exclusive_scan` | library, CLI |
| `heap-order` | **review**: `std::priority_queue`, `std::make_heap`, `std::push_heap`, `std::pop_heap`, `std::sort_heap` (and `std::ranges::` forms). The suppression must show the comparator is a strict total order ending in the push sequence number (D6) | library, CLI |
| `two-draws` | two random draws on the same generator in one full expression: `.next(`, `.next_u32(`, `.uniform_*(`, `.chance(`, `.chance_ratio(`, `.weighted_index(`, `.shuffle(` on the same receiver text, or `splitmix64_next(` on the same argument (P0-01 4, D9) | library, CLI |

### History (P3-00 4.5, 4.6; P3-04 6.1, 6.2)

| Rule | Reports | Applies to |
| --- | --- | --- |
| `history-sequential-rng` | `Rng` (the type, its constructor and `Rng::from_state`), calls of `splitmix64_next(`, and `#include "worldgen/core/rng.hpp"`. Rule H4: every random decision of the history is a keyed draw, `history::draw(stream_key, w0, a, b, k)` and the helpers `pick`, `chance` and `weighted` (`worldgen/history/draw.hpp`), so that adding or removing one decision shifts no other. A draw from a sequential stream would make every later decision depend on how many draws came before. Added by the P3-02 names audit | library files whose path starts with `worldgen/src/history/`, `worldgen/include/worldgen/history/`, `worldgen/src/stages/chronology`, `worldgen/src/stages/history`, `worldgen/include/worldgen/stages/chronology` or `worldgen/include/worldgen/stages/history` (`HISTORY_DIRS`), and the derivation code, files whose path starts with `worldgen/src/derive/`, `worldgen/include/worldgen/derive/`, `worldgen/include/worldgen/stages/routes`, `worldgen/include/worldgen/stages/sites`, `worldgen/include/worldgen/stages/marks`, `worldgen/include/worldgen/stages/spellbooks`, `worldgen/include/worldgen/stages/hooks`, `worldgen/include/worldgen/stages/rock`, `worldgen/include/worldgen/stages/sky`, `worldgen/include/worldgen/stages/structures`, `worldgen/include/worldgen/stages/plans`, `worldgen/include/worldgen/stages/moods`, `worldgen/include/worldgen/stages/creatures` or `worldgen/include/worldgen/stages/matter` (`DERIVE_DIRS`; spec P6-03 12 has the same keyed-draws-only rule for the derivation stages; added by the P6-03 delta audit, the first audit's advisory A4; the marks header by the P6-05 audit, the spellbooks, hooks and rock headers by the P6-07a audit, the matter, plans, moods and creatures headers by the P6-09b audit); not the geography stages, which use `Rng` by P0-01 6. A history stage file with another name must be added to `HISTORY_DIRS`, and a derivation stage outside `worldgen/src/derive/` to `DERIVE_DIRS` |
| `history-live-iteration` | A range-for loop over `State::civs()`, `settlements()` or `relations()` (through `.` or `->`, or the members `civs_`, `settlements_`, `relations_`) whose body calls `found_civilization(`, `found_settlement(`, `open_relation(` or `close_relation(`. Founding appends to the vector the loop iterates: when the vector reallocates, the loop's iterators (and any span or reference into it) dangle, and when it reallocates depends on the standard library's growth factor (libstdc++ and libc++ double, MSVC grows by half), so the undefined behaviour can differ between platforms. `close_relation` erases from the map being iterated. Iterate over ids up to a count taken before the loop, or collect the changes and apply them after it. A call in the body of a *founding proxy* counts too, for a loop over `civs()` or `settlements()`: a function defined in the same file whose body calls `found_civilization(` or `found_settlement(`, directly or through another such function of the file (added by the P3-09 conflict balance audit, for the flight of a last refuge, which founds in `flee()` below `siege()`, `battle()` and `fight()`). A helper defined in another file is not seen. Added by the P3-04 engine audit | the same files as `history-sequential-rng` (`HISTORY_DIRS`) |
| `history-held-reference` | A local `Civilization&`, `Settlement&`, `Civilization*` or `Settlement*`, a `std::span<const Civilization>` or `std::span<const Settlement>`, or an `auto&` / `auto*` / `auto` whose initializer is exactly a call of `.civ(`, `.settlement(`, `.civs()` or `.settlements()`, that is used after a later `found_civilization(` or `found_settlement(` call in the same block (a use inside the founding's own arguments does not count: they are evaluated before the vector grows). The other form of the P3-04 audit's A1: the founding may reallocate the vector, so the reference dangles on one standard library and not on another. Re-fetch by id after the founding, or copy the fields first. A call of a founding proxy (a function of the same file that founds, directly or through another such function of the file; see `history-live-iteration`) counts as a founding (P3-09 audit). Not seen: a founding inside a helper defined in another file, a use earlier in a loop body that runs after a founding later in the previous iteration, and references stored in members (P3-05 13.1 item 1 forbids those). Added by the P3-05 peoples audit | the same files as `history-sequential-rng` (`HISTORY_DIRS`) |
| `history-member-held-reference` | A local `Monster&`, `Site&`, `Monster*` or `Site*`, or an `auto&` / `auto*` whose initializer is exactly a call of `monster(` or `site(`, that is used after a later call in the same block that grows the vector it points into: `monsters_` or `sites_` followed by `.push_back(`, `.emplace_back(`, `.emplace(`, `.insert(`, `.resize(`, `.assign(`, `.clear(`, `.erase(` or `.reserve(`, or a call of a function of the same file whose body does so (directly or through another such function). The subsystem-owned form of `history-held-reference`: `MonstersSubsystem` keeps its monsters and sites in member vectors and hands out references by id, and an append may reallocate the vector, so the reference dangles on one standard library and not on another. A `Monster&` is not affected by growing `sites_`, nor a `Site&` by growing `monsters_`. Re-fetch by id after the append, or copy the fields first. Not seen: the same limits as `history-held-reference`, and vectors of other subsystems (add the type to `_MEMBER_VECTORS` and the accessor to `_MEMBER_ACCESSORS`; the patterns are built from them). Added by the P5-02 beasts and monsters audit. The P5-03 race relations audit added `Place&` / `Place*` and `place(`, into `RelationsSubsystem::places_`, which `know_settlements` grows and with it the people ledger's `moved` and `displaced`. The P5-06 figures audit added `Figure&` / `Figure*` and `figure(`, into `FiguresSubsystem::figures_` (grown by `new_figure` and every function of the file that calls it), and `Line&` / `Line*` and `line(`, into `lines_`, which `line(civ)` itself resizes when `civ` is past its end, so any later `line(` call counts as a growth; the initializer of the declaration itself does not count. The P5-11 artifacts audit added `Artifact&` / `Artifact*` and `artifact(`, into `ArtifactsSubsystem::artifacts_` (grown by `try_make`), and `Holding&` / `Holding*` and `open_holding(`, into an artifact's `holdings` (grown by `open` and `move`, so by every move of 6.7); a call of `std::move(` also counts as a growth there, since the rule matches calls by name, which errs on the safe side. The FA-01 vassalage audit added spans handed out by value: a `std::span<...>`, `auto` or `auto&` initialized by a call of `vassals(` points into `VassalageSubsystem::vassals_of_`, which `rebuild()` clears at every change of a bond (so `open_bond`, `free_vassal`, `submit`, the endings and shedding all count as growths); copy the ids into a vector before such a call (`_SPAN_ACCESSORS`). The FA-02 faiths audit added the span of `hidden_in(` (`DivineView`), into `PantheonSubsystem::hidden_by_settlement_`, which `rebuild_hidden_index()` clears at every change of a hidden row (so `go_under`, `close_hidden` and, in its own file, every caller of `close_hidden` count as growths) | the same files as `history-sequential-rng` (`HISTORY_DIRS`) |
| `history-local-chance` | In history code other than `worldgen/src/history/chance.hpp`, `draw.hpp` and `draw.cpp`: a definition (a function whose `)` is followed by `{`, or a lambda `chance_pm = [`) of `chance_pm`, `chance_ppm` or `chance_scaled`, or a free call of `chance(` (the `Fx` form of `draw.hpp`, also as `history::chance(`). The chance tests of P3-05 3.3 have one copy, `chance.hpp`; a second copy can drift and change a world on one path only. Use `chance_detail::chance_pm`, `chance_ppm` or `chance_scaled` (`using chance_detail::chance_pm;` is fine). A wrapper of another name that calls `chance_scaled` (P5-02's `chance_ppb`) is not reported; a copy of the formula under another name is reported through its `chance(` call. Not seen: a copy that avoids `chance(` and compares the draw by hand. Added by the FA-05 stage-close audit (FA-05 7 item 6) | the same files as `history-sequential-rng` (`HISTORY_DIRS`), except those three |

### Platform input and output

| Rule | Reports | Applies to |
| --- | --- | --- |
| `environment` | calls of `getenv(`, `std::getenv(`, `secure_getenv(`, `_wgetenv(`, `getenv_s(`, `_dupenv_s(`, ...; `GetEnvironmentVariable*`, `GetEnvironmentStrings*`; `environ`, `_environ`, `_wenviron`. The library takes the environment as an argument (P0-03 7.6, P1-00 6.3) | library only |
| `directory-iteration` | **review**: `directory_iterator`, `recursive_directory_iterator`, `opendir(`, `readdir(`, `scandir(`, `_findfirst*(`, `FindFirstFile*(`, `FindNextFile*(`. The suppression must show the entries are sorted (or their order discarded) before use | library, CLI |
| `number-text` | text to number or number to text through the C library or locale: `strto*`, `wcsto*`, `ato*`, `std::sto*`, `std::to_string`, `std::to_wstring`, the `printf` and `scanf` families (with `_s` and `_snprintf` forms), `ecvt`/`fcvt`/`gcvt`, `strfrom*`. Use `std::to_chars`/`std::from_chars` on integers or the project's formatting | library, CLI |
| `stream-format` | `std::cout`/`cerr`/`clog`/`cin` (and `w` forms), string streams (`[w][i\|o]stringstream`, `strstream`, `spanstream`, `osyncstream`), iomanip manipulators (`setprecision`, `setw`, `fixed`, `put_time`, ...); `#include` of `<iostream>`, `<sstream>`, `<iomanip>`, `<strstream>`, `<spanstream>`, `<syncstream>` | library, CLI |
| `unchecked-write` | a call of `fwrite`, `fputs`, `fputc`, `putc`, `puts`, `putchar`, `fflush`, `fclose`, `fprintf`, `printf`, ... used as a statement, so its result is thrown away (including `(void)` and `static_cast<void>(...)`). A failed write must change the exit status (P0-04 4.6) | library, CLI |
| `sqlite-value-type` | `sqlite3_bind/column/result/value_double`, `sqlite3_bind/column/result/value_int` (not `_int64`): a float or a 32-bit integer stored or read (P0-02 5.3) | library, CLI |

### SQL text

String literals in `worldgen/src/db/`, `worldgen/src/inspect/`,
`worldgen/include/worldgen/db/` and `worldgen/include/worldgen/inspect/` are
read as SQL. Adjacent literals (`"SELECT a " "FROM t"`) are joined, raw strings
are read, and SQL comments and quoted SQL strings and identifiers (`'real'`,
`"real"`) are skipped. A literal is taken to be SQL when it starts with an
upper-case statement keyword (`SELECT`, `CREATE`, `PRAGMA`, ...) or contains
an upper-case clause keyword (`FROM`, `WHERE`, `ORDER BY`, `VALUES`, ...); this
is the project's convention, and it keeps prose in messages ("select a
layer") out. Inside SQL the checks ignore case. A finding is reported on the
line of the first literal of the group.

| Rule | Reports |
| --- | --- |
| `sql-autoincrement` | `AUTOINCREMENT` |
| `sql-maintenance` | `ANALYZE`, `PRAGMA optimize`, `PRAGMA incremental_vacuum`, `VACUUM` not followed by `INTO` (or `VACUUM schema INTO`) |
| `sql-setting` | `journal_mode = WAL`; `auto_vacuum =` anything but `NONE` or `0` |
| `sql-real` | `REAL`, `FLOAT`, `DOUBLE`, `NUMERIC`, `DECIMAL` as words in SQL (a column type or a `CAST`) |
| `sql-unordered-select` | **review**: a `SELECT` with no `ORDER BY` in the same joined text. Suppress with the reason order cannot matter: at most one row (unique key, aggregate without `GROUP BY`), or `ORDER BY` appended to a built string later |

### Source encoding

| Rule | Reports | Applies to |
| --- | --- | --- |
| `non-ascii-literal` | a character of U+0080 or above (or a byte that is not valid UTF-8) inside a string or character literal, including raw strings and literals with a prefix (`u8`, `u`, `U`, `L`); one finding per literal, at its first such character. Comments are not checked. The bytes of such a literal depend on the compiler's source and execution character sets (`/utf-8` on MSVC, the UTF-8 default of GCC and Clang, which `-finput-charset` or an editor re-saving the file can change). Write the UTF-8 bytes as hex escapes and split the literal after the last one, because a hex digit would otherwise extend the escape: `"\xC2\xB0" "C"`, not `"\xC2\xB0C"` (added by the P4-02 audit) | library, CLI |

### Build configuration

| Rule | Reports | Applies to |
| --- | --- | --- |
| `fp-pragma` | `#pragma float_control`, `fp_contract`, `fenv_access`, `STDC FP_CONTRACT`/`FENV_ACCESS`/`FENV_ROUND`/`CX_LIMITED_RANGE`, `clang fp`, `GCC optimize`, `optimize`; `_Pragma(`, `__pragma(` (their text cannot be read); `__attribute__((optimize...` and `[[gnu::optimize...` | library, CLI |
| `cmake-fp-flag` | `-ffast-math`, `-Ofast`, `-funsafe-math-optimizations`, `-ffinite-math-only`, `-fassociative-math`, `-freciprocal-math`, `-fno-signed-zeros`, `-fno-trapping-math`, `-fcx-limited-range`, `-ffp-contract=fast` or `=on`, `-ffp-model=fast`, `/fp:fast`, `/fp:contract` (also `-fp:` and inside generator expressions). `#` comments are ignored; `-fno-fast-math`, `-ffp-contract=off` and `/fp:precise` are fine | the CMake files of the default scope |
| `toml-config` | every macro that the `#if !defined(TOML_X) \|\| TOML_X != v ... #error` guard of `worldgen/src/data/toml_document.cpp` requires must appear, with the same value, in `target_compile_definitions(unmapped_tomlplusplus INTERFACE ...)` of `extern/CMakeLists.txt`. A missing macro is reported on the `target_compile_definitions` line, a wrong value on its own line; a missing guard is itself a finding | default scan only |

### Suppression hygiene

| Rule | Reports |
| --- | --- |
| `bad-suppression` | a suppression comment that is malformed, names an unknown rule or gives no reason |
| `unused-suppression` | a suppression that silences nothing (stale, or names the wrong rule) |

### Heuristics and known limits

- For `c-rand`, `wall-clock`, `setlocale` and every C function named in
  `environment`, `directory-iteration`, `number-text`, `hardware-concurrency`,
  `thread`, `thread-identity` and `unchecked-write`: member calls
  (`x.time()`, `p->printf()`), other namespaces' functions (`other::getenv()`)
  and declarations (`int time();`) are not reported. The declaration test is
  a heuristic: a name preceded by an identifier other than
  `return`/`throw`/`case`/..., or by `*`, `&` or `>`, is taken to be a
  declaration, so `a * time(nullptr)` is missed.
- `two-draws` treats as sequence points: `;`, braces, the parentheses of
  `if`/`while`/`for`/`switch`, the `?` and `:` of a conditional (the condition
  is evaluated first, then one branch), and a comma that is not inside
  parentheses or brackets (declarators, braced-init-list elements and comma
  operands are evaluated left to right). It pairs only draws on the same
  receiver text, so `a.next() == b.next()` on two generators is allowed and an
  alias of one generator under two names is missed. Draws on either side of a
  brace (`Pair{r.next()} + r.next()`) or in different operands of `?:`
  (`f(c ? r.next() : 0, r.next())`) are not paired.
- `unchecked-write` sees only a call used as a whole statement; a result
  stored in a variable that is never read is not detected.
- `stream-format` bans formatted string and console streams outright; number
  insertion into an `std::ofstream` (`file << n`) cannot be told from a shift
  and is not reported. Binary `std::ifstream`/`std::ofstream` `read`/`write`
  are fine.
- `std::format` and `std::to_chars` are not reported (integer formatting
  through them is locale-independent; floating-point values are already
  `float-type`).

**Allow-lists.** `WIDE_TYPE_ALLOWLIST` (spec P0-01 5.3: the fast path of
`mul_u64_wide` and `divmod_u128_u64`) holds `worldgen/src/core/wide.cpp`, the
only file exempt from `wide-int-type`. `PARALLEL_ALLOWLIST` (P0-01 4.2, P1-00
D10: the one parallel facility) holds `worldgen/src/core/parallel.cpp`, the
only file exempt from `thread` and `shared-state`. Every other rule still
applies in both. Adding a file to either needs a spec change.

## Suppressing a finding

A finding the reviewer has checked is silenced with a comment that names the
rule and gives the reason:

```cpp
// determinism-lint: allow(unstable-sort) -- comparator orders by (region_id, cell_index), unique per element
std::sort(cells.begin(), cells.end(), by_region_then_index);

std::sort(ids.begin(), ids.end());  // determinism-lint: allow(unstable-sort) -- uint64 ids: equal elements are indistinguishable

// determinism-lint: allow(heap-order) -- comparator orders by (key, seq), seq the unique push counter (P1-00 D6)
std::priority_queue<Entry, std::vector<Entry>, ByKeyThenSeq> queue;
```

- Syntax: `determinism-lint: allow(rule[, rule...]) -- reason`, in a `//` or
  `/* */` comment.
- Placement: at the end of the offending line, or on its own line directly
  above it (several suppression lines may be stacked). For a construct split
  over several lines, the finding is on the line where it starts; for SQL,
  on the line of the first string literal of the statement.
- The reason is mandatory (at least 10 characters) and should say why the
  result cannot depend on platform or library, not merely that it is fine.
- A suppression that is malformed, names an unknown rule, has no reason, or
  suppresses nothing is itself a finding, so suppressions cannot go stale
  silently.
- `cmake-fp-flag` and `toml-config` cannot be suppressed: fix the build files.
- Suppressions are reviewed in the determinism audit. Prefer changing the code
  (`std::stable_sort`, fixed-width types, `ORDER BY`) over suppressing.

## Self-test

`selftest/` holds snippet files (not compiled, not part of any build). A line
that must be reported ends with a marker comment `// expect: rule[, rule]`
(`# expect: rule` in `.cmake` snippets); every other line must produce
nothing. `--self-test` checks that the lint reports exactly the marked
`(line, rule)` pairs in every file, and that every rule is exercised by at
least one snippet. A C++ snippet whose first lines contain
`lint-selftest-path: <path>` is scanned as if it were that repository path,
which selects its area (library, CLI), the allow-lists and the SQL
directories (and the history directories); other snippets get every rule
but `history-sequential-rng`, `history-live-iteration`, `history-held-reference`,
`history-member-held-reference` and `history-local-chance`.

| File | Checks |
| --- | --- |
| `bad_constructs.cpp` | every P0-01 rule fires on its constructs; also `ctype`, `int-abs`, `packed-bool` and `pointer-order` (with near misses: a pointer as mapped value, an array of pointers, `std::less` of an integer) |
| `bad_suppressions.cpp` | valid suppressions silence; malformed, reasonless, unknown-rule and unused ones are reported |
| `bad_concurrency.cpp` | `thread`, `shared-state`, `thread-identity`, `hardware-concurrency`, `unordered-reduction`, `heap-order` (and a suppressed heap) |
| `bad_platform_io.cpp` | `fp-pragma`, `environment`, `directory-iteration`, `number-text`, `stream-format`, `sqlite-value-type`, `unchecked-write`, `two-draws` |
| `bad_encoding.cpp` | `non-ascii-literal` in plain, joined, raw, prefixed and character literals; near misses (non-ASCII in comments, the hex-escape and `\u` forms, an escaped quote before the character) |
| `bad_sql.cpp` | the SQL rules, as a file of `worldgen/src/db/`; joined and raw literals; near misses (`VACUUM INTO`, `journal_mode = MEMORY`, `'real'` in an SQL string, `REAL` in a message, lower-case prose) |
| `bad_history.cpp` | `history-sequential-rng`, as a file of `worldgen/src/history/`: the `rng.hpp` include, `Rng` and `Rng::from_state`, `splitmix64_next(`; near misses (keyed draws, `Rng` in a comment and a literal, identifiers containing the names) |
| `bad_derive.cpp` | `history-sequential-rng`, as a file of `worldgen/src/derive/`: the `rng.hpp` include, `Rng`, `splitmix64_next(`; near misses (the keyed draws of stream 162, `Rng` in a comment and a literal, an identifier containing the name) |
| `bad_history_live.cpp` | `history-live-iteration`, as a file of `worldgen/src/history/`: range-for over `civs()`, `settlements()` (a body without braces), `relations()` (structured bindings) and `civs_`; near misses (a loop that only reads, ids up to a count taken first, changes collected and applied after the loop, a founding after the loop, the pattern in a comment and a literal) |
| `bad_history_held.cpp` | `history-held-reference`, as a file of `worldgen/src/history/`: a `Settlement&`, a `Civilization*`, a `std::span<const Settlement>`, a `const auto&` and an `auto` span used after a founding; near misses (fields copied first, the reference only in the founding's arguments, re-fetched after, a block that ends before the founding, another type, a range-for variable, an integer computed from `civs().size()`) |
| `bad_history_proxy.cpp` | founding proxies, as a file of `worldgen/src/history/`: a `Settlement&` and a `const auto&` used after a call of a function of the file that founds (one directly, one through another function), and a range-for over `settlements()` that calls one; near misses (a helper that does not found, fields copied first, re-fetched after, the reference only in the proxy's arguments, a loop over ids, a loop over `relations()`) |
| `bad_history_member_held.cpp` | `history-member-held-reference`, as a file of `worldgen/src/history/`: a `const Site&` used after `sites_.push_back(`, a `Monster*` after `monsters_.emplace_back(`, an `auto&` from `site(` after a call of a function of the file that appends to `sites_` through another; near misses (a `Monster&` across a `sites_` append, fields copied first, the reference only in the append's arguments, re-fetched after, a block that ends before the append, a range-for variable, another type) |
| `bad_history_place_held.cpp` | `history-member-held-reference` for `RelationsSubsystem::places_`: a `Place&` used after `displaced(` (which grows `places_` through `know_settlements`), a `const Place*` after `places_.emplace_back(`, an `auto&` from `place(` after `know_settlements(`; near misses (fields copied first, re-fetched after, a `PlaceMemory&` across an append) |
| `bad_history_vassal_span_held.cpp` | `history-member-held-reference` for `VassalageSubsystem::vassals_of_`: a `std::span` from `vassals(` used after `free_vassal(` (which calls `rebuild()`), an `auto` after `rebuild()`, a span from `this->vassals(` after `vassals_of_.clear()`; near misses (copied into a vector first, re-fetched after, a range-for over `vassals(`) |
| `bad_history_hidden_span_held.cpp` | `history-member-held-reference` for `PantheonSubsystem::hidden_by_settlement_`: a `std::span` from `hidden_in(` used after `close_hidden(` (which calls `rebuild_hidden_index()`), an `auto` after `rebuild_hidden_index()`, a span from `this->hidden_in(` after `hidden_by_settlement_.clear()`; near misses (copied into a vector first, re-fetched after, a range-for over `hidden_in(`) |
| `bad_history_local_chance.cpp` | `history-local-chance`, as a file of `worldgen/src/history/`: local definitions of `chance_pm` and `chance_scaled` (with `noexcept`), a lambda `chance_ppm`, free and `history::`-qualified calls of `chance(`; near misses (`using chance_detail::chance_pm;`, a `chance_ppb` wrapper that calls `chance_scaled`, a declaration, a lambda `chance_of`, a member `.chance(`, the names in a comment and a literal) |
| `good_history_scope.cpp` | `Rng` and its header are allowed in a geography stage (`worldgen/src/stages/elevation_selftest.cpp`); `history-live-iteration` does not apply there |
| `bad_flags.cmake` | `cmake-fp-flag`, with comments and allowed flags as near misses |
| `toml_config/` | `toml-config`: a guard and a CMake fixture with one macro missing and one wrong (a source without a guard must also fail) |
| `good_ignored.cpp` | comments, string/char/raw literals, digit separators, `long long`, identifiers containing banned words, member and other-namespace functions, declarations, the project's own functions |
| `good_new_ignored.cpp` | the same for the P1 rules and `ctype` (the project's `to_lower` and `is_lower`, a member `tolower`, another namespace's `toupper`): banned names in comments and literals, identifiers that contain them, members, used write results, one draw per statement, sequenced draws and draws on two generators; the project's `Fx` `abs` (unqualified and namespaced), members and other namespaces' `abs`/`labs`, `std::vector<std::uint8_t>` and other namespaces' `vector<bool>` |
| `good_wide_allowlisted.cpp` | `__int128` is allowed in `wide.cpp`; other rules still apply |
| `good_parallel_allowlisted.cpp` | threads and atomics are allowed in `parallel.cpp`; thread identity, `hardware_concurrency` and other rules still apply |
| `good_cli_scope.cpp` | as CLI code: `getenv` and SQL text are not reported; threads, `number-text` and `unchecked-write` are; suppressed `<thread>` and `hardware_concurrency` |
| `good_lib_scope.cpp` | as library code outside the SQL directories: SQL text is not read; `environment`, `thread` and `shared-state` are reported |

When a rule is added or changed, add bad and good lines for it here.

## Not in scope: the Godot extension

`gdext/` is presentation code that never writes a world, so the lint does not
scan it (its CMake files are scanned for floating-point flags, because the
project-wide flags reach it). It legitimately uses `float`, Godot's math and
the engine's threads. It reads worlds only through the library's
`worldgen::db::WorldReader`, whose SQL this lint already reads. What would be
worth checking there, by review or a small separate rule set, is that it stays
that way: no `#include <sqlite3.h>` or `sqlite3_*` call of its own, no use of
`WorldWriter` or `generate_world`, so it can never write or reorder a world.
