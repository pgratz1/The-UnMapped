// worldgen-cli and P6-09 site plans (docs/specs/p6-09-site-plans.md r2) 27.1 `worldgen-cli-tests-structures`: `generate
// --until creatures`, `--until structures` and the full run (3), report v18 with and without [structures] (21), `render
// --site-plan` for an owner of each family and a member, the refusals of 22 (a site without a plan, a plot of a town
// plan, a bad level, a scale outside 1 to 8), `--level`, `--hold-plan`, and a kit refused by its data check (13).
//
// Every case needs generator 0.59.0 and the switch UNMAPPED_P609_API (worldgen/tests/derive/p6_09_api.hpp); before
// integration each returns with a MESSAGE.

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "../../../worldgen/tests/derive/p6_09_checks.hpp"
#include "cli_test_support.hpp"
#include "worldgen/version.hpp"

#define UNMAPPED_P609_API 1   // integration: uncomment (the same switch as worldgen/tests/derive/p6_09_api.hpp)

namespace {

using namespace clitest;
namespace ps = p609_f;

bool integrated() {
#if defined(UNMAPPED_P609_API)
    return (worldgen::GENERATOR_VERSION == std::string_view("0.60.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.61.0") || (worldgen::GENERATOR_VERSION == std::string_view("0.63.0") || worldgen::GENERATOR_VERSION == std::string_view("0.63.0"))));   // P6-09d: the golden is re-recorded at 0.60.0
#else
    return false;
#endif
}
#define P609_CLI_REQUIRE_INTEGRATED()                                                              \
    do {                                                                                           \
        if (!integrated()) {                                                                       \
            MESSAGE("P6-09 not integrated (UNMAPPED_P609_API, generator 0.60.0): case not run");   \
            return;                                                                                \
        }                                                                                          \
    } while (false)

fs::path game_data() { return clitest::control_data(); }   // P6-09a L-A42: the control root
std::vector<std::string> gen_args(const Sandbox& sb, const std::string& name, const fs::path& data, std::uint64_t seed, int size,
                                  const std::string& until) {
    std::vector<std::string> args = {"--out", u8(sb.file(name + ".db")), "--data", u8(data), "--seed", std::to_string(seed),
                                     "--map-size", std::to_string(size)};
    if (!until.empty()) {
        args.push_back("--until");
        args.push_back(until);
    }
    return args;
}
fs::path make(const Sandbox& sb, const std::string& name, std::uint64_t seed = 0, int size = 512, const std::string& until = "") {
    return sb.generate(gen_args(sb, name, game_data(), seed, size, until));
}
std::string run_ok(const Sandbox& sb, const std::vector<std::string>& args) {
    const ProcessResult r = sb.cli(args);
    INFO("stderr: ", r.err);
    REQUIRE(r.exit_code == EXIT_OK);
    return r.out;
}
bool has_table_line(const std::string& detail, const std::string& table) { return detail.find("\ntable " + table + " ") != std::string::npos; }
std::string table_line(const std::string& detail, const std::string& table) {
    const auto at = detail.find("\ntable " + table + " ");
    return at == std::string::npos ? std::string() : detail.substr(at + 1, detail.find('\n', at + 1) - at - 1);
}
struct Png {
    std::uint32_t width = 0, height = 0;
    unsigned depth = 0, colour = 0;
};
Png png_head(const fs::path& p) {
    const Bytes b = read_bytes(p);
    REQUIRE(b.size() > 33U);
    const auto be32 = [&](std::size_t o) {
        return (std::uint32_t{b[o]} << 24U) | (std::uint32_t{b[o + 1]} << 16U) | (std::uint32_t{b[o + 2]} << 8U) | std::uint32_t{b[o + 3]};
    };
    return {be32(16), be32(20), b[24], b[25]};
}

}  // namespace

TEST_SUITE("cli") {

TEST_CASE("cli P6-09 3, 17, 21: --until creatures writes no structures, --until structures all nine tables, the full run the same") {
    P609_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path cre = make(sb, "creatures", 0, 512, "creatures"), st = make(sb, "structures", 0, 512, "structures"), full = make(sb, "full", 0, 512);
    const std::string hc = run_ok(sb, {"hash", "--db", u8(cre), "--detail"}), hs = run_ok(sb, {"hash", "--db", u8(st), "--detail"}),
                      hf = run_ok(sb, {"hash", "--db", u8(full), "--detail"});
    const auto golden = ps::case_lines("structures-small-0-512", "table");   // shipped data = structures-small (27.4)
    REQUIRE(golden.size() == 9U);
    // `hash --detail` prints `table <name> <hash>` (P0-04 8), so the row counts are read from the files (L-16)
    const ps::World wc = ps::load_world(u8(cre)), wf = ps::load_world(u8(full));
    const auto row_counts = [](const ps::World& w) {
        return std::vector<std::size_t>{w.kits.size(), w.styles.size(), w.diggers.size(), w.st.size(), w.sites.size(),
                                        w.levels.size(), w.rooms.size(), w.links.size(), w.items.size()};
    };
    const std::vector<std::size_t> nc = row_counts(wc), nf = row_counts(wf);
    for (std::size_t i = 0; i < 9; ++i) {
        const std::string& t = ps::new_tables()[i];
        CAPTURE(t);
        REQUIRE(has_table_line(hc, t));
        CHECK(nc[i] == 0U);   // the table exists, with no row
        CHECK(table_line(hs, t) == table_line(hf, t));
        const auto g = ps::words(golden[i]);                  // <table> <rows> <hash of the reference's own row text>
        CHECK(std::to_string(nf[i]) == g.at(1));
    }
    const std::string rc = run_ok(sb, {"report", "--db", u8(cre)}), rs = run_ok(sb, {"report", "--db", u8(st)}),
                      rf = run_ok(sb, {"report", "--db", u8(full)});
    CHECK(rc.rfind(std::string(ps::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(rf.rfind(std::string(ps::REPORT_HEADER) + "\n", 0) == 0);
    CHECK(ps::structures_block(rc).empty());
    CHECK(ps::structures_block(rs) == ps::structures_block(rf));
    CHECK(ps::structures_block(rf) == ps::case_lines("structures-small-0-512", "report"));
    CHECK(rs.find("\n[sky]\n") == std::string::npos);
    CHECK(rf.find("\n[sky]\n") != std::string::npos);
}

TEST_CASE("cli P6-09 22: render --site-plan draws an owner of each family and a member; --level one panel; --hold-plan a hold") {
    P609_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "w", 0, 512);
    const ps::World w = ps::load_world(u8(db));
    using namespace ps::col;
    std::map<ps::I64, const ps::IRow*> by_id;
    for (const ps::IRow& s : w.st) by_id[s[S_ID]] = &s;
    std::set<ps::I64> families;
    bool member_done = false, hold_done = false;
    const auto panel = [&](ps::I64 id, ps::I64& levels, ps::I64& pw, ps::I64& ph, ps::I64& lowest, int scale) {
        ps::I64 u0 = 1 << 20, v0 = 1 << 20, u1 = -(1 << 20), v1 = -(1 << 20);
        const auto grow = [&](ps::I64 u, ps::I64 v) {
            u0 = std::min(u0, u);
            v0 = std::min(v0, v);
            u1 = std::max(u1, u);
            v1 = std::max(v1, v);
        };
        for (const ps::IRow& r : w.rooms) {
            if (r[0] != id) continue;
            grow(r[R_U0], r[R_V0]);
            grow(r[R_U1], r[R_V1]);
        }
        for (std::size_t i = 0; i < w.links.size(); ++i) {
            if (w.links[i][0] != id) continue;
            const auto pts = ps::decode_points(w.points[i]);
            REQUIRE(pts.has_value());
            for (const ps::Pt& p : *pts) grow(p.first, p.second);
        }
        levels = 0;
        lowest = 0;
        for (const ps::IRow& l : w.levels) {
            if (l[0] != id) continue;
            ++levels;
            lowest = std::min(lowest, l[1]);
        }
        pw = (u1 - u0 + 12) * scale;
        ph = (v1 - v0 + 12) * scale;
    };
    for (const ps::IRow& r : w.sites) {
        const ps::I64 site = r[0], id = r[1], role = r[2];
        if (role != 1 && role != 2) continue;   // roles 3 to 5 name no structure
        const ps::IRow& s = *by_id.at(id);
        const bool owner = role == 1 && s[S_OWNER_TYPE] == 9 && families.insert(s[S_FAMILY]).second;
        const bool member = role == 2 && !member_done;
        if (!owner && !member) continue;
        member_done = member_done || member;
        CAPTURE(site);
        ps::I64 levels = 0, pw = 0, ph = 0, lowest = 0;
        // R2-4: the default scale is the largest whole scale 1..32 with the picture at most 1600 by 1200
        panel(id, levels, pw, ph, lowest, 1);
        const auto default_scale = [&](ps::I64 panels) {
            ps::I64 best = 1;
            for (ps::I64 sc = 1; sc <= 32; ++sc)
                if (panels * pw * sc + (panels - 1) * 8 <= 1600 && ph * sc <= 1200) best = sc;
            return best;
        };
        const ps::I64 sa = default_scale(levels), so = default_scale(1);
        run_ok(sb, {"render", "--db", u8(db), "--site-plan", std::to_string(site)});   // default scale, default file name
        const fs::path got = sb.out_dir() / (u8(db.stem()) + ".site-plan-" + std::to_string(site) + ".png");
        REQUIRE(fs::exists(got));
        const Png all = png_head(got);
        CHECK(all.width == static_cast<std::uint32_t>(levels * pw * sa + (levels - 1) * 8));
        CHECK(all.height == static_cast<std::uint32_t>(ph * sa));
        CHECK(all.depth == 8U);
        run_ok(sb, {"render", "--db", u8(db), "--site-plan", std::to_string(site), "--level", std::to_string(lowest)});
        const fs::path one = sb.out_dir() / (u8(db.stem()) + ".site-plan-" + std::to_string(site) + "-L" + std::to_string(lowest) + ".png");
        REQUIRE(fs::exists(one));
        CHECK(png_head(one).width == static_cast<std::uint32_t>(pw * so));
        panel(id, levels, pw, ph, lowest, 1);
        const fs::path out1 = sb.file("s1-" + std::to_string(site) + ".png");
        run_ok(sb, {"render", "--db", u8(db), "--site-plan", std::to_string(site), "--scale", "1", "--out", u8(out1)});
        CHECK(png_head(out1).height == static_cast<std::uint32_t>(ph));
        // a bad level and a bad scale
        const ProcessResult bad = sb.cli({"render", "--db", u8(db), "--site-plan", std::to_string(site), "--level", "99", "--out", u8(sb.file("x.png"))});
        CHECK(bad.exit_code == 3);
        CHECK_MESSAGE(bad.err.find("structure: no level 99") != std::string::npos, bad.err);
        for (const char* sc : {"0", "33", "x"}) {
            const ProcessResult q = sb.cli({"render", "--db", u8(db), "--site-plan", std::to_string(site), "--scale", sc, "--out", u8(sb.file("y.png"))});
            CHECK(q.exit_code != EXIT_OK);
        }
    }
    CHECK(families.size() >= 3U);
    CHECK(member_done);
    for (const ps::IRow& s : w.st) {
        if (s[S_OWNER_TYPE] != 4 || hold_done) continue;
        hold_done = true;
        run_ok(sb, {"render", "--db", u8(db), "--hold-plan", std::to_string(s[S_OWNER])});
        CHECK(fs::exists(sb.out_dir() / (u8(db.stem()) + ".hold-plan-" + std::to_string(s[S_OWNER]) + ".png")));
    }
    CHECK(hold_done);
    const ProcessResult nh = sb.cli({"render", "--db", u8(db), "--hold-plan", "99999999", "--out", u8(sb.file("h.png"))});
    CHECK(nh.exit_code != EXIT_OK);
}

TEST_CASE("cli P6-09 22: render --site-plan exits 3 for a site with no plan, a plot of a town plan and a world without the stage") {
    P609_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const fs::path db = make(sb, "w", 0, 512);
    const ps::World w = ps::load_world(u8(db));
    std::set<ps::I64> covered;
    bool plot = false, none = false;
    for (const ps::IRow& r : w.sites) {
        covered.insert(r[0]);
        if (r[2] == 5 && !none) {   // role 5: no structure
            none = true;
            const ProcessResult q = sb.cli({"render", "--db", u8(db), "--site-plan", std::to_string(r[0]), "--out", u8(sb.file("n5.png"))});
            CHECK(q.exit_code == 3);
            CHECK_MESSAGE(q.err.find("structure: site s" + std::to_string(r[0]) + " has no site plan") != std::string::npos, q.err);
        }
        if (r[2] == 3 && !plot) {   // role 3: a plot of a town plan
            plot = true;
            const ProcessResult q = sb.cli({"render", "--db", u8(db), "--site-plan", std::to_string(r[0]), "--out", u8(sb.file("n3.png"))});
            CHECK(q.exit_code == 3);
            const std::string want = "structure: site s" + std::to_string(r[0]) + " is plot " + std::to_string(r[4]) + " of plan p" + std::to_string(r[3]);
            CHECK_MESSAGE(q.err.find(want) != std::string::npos, q.err);
        }
    }
    CHECK(plot);
    for (const auto& [id, site] : w.site) {   // a site with no structure_site row: a battlefield or a grave
        if (covered.count(id)) continue;
        const ProcessResult q = sb.cli({"render", "--db", u8(db), "--site-plan", std::to_string(id), "--out", u8(sb.file("n0.png"))});
        CHECK(q.exit_code == 3);
        CHECK_MESSAGE(q.err.find("structure: site s" + std::to_string(id) + " has no site plan") != std::string::npos, q.err);
        break;
    }
    const fs::path cre = make(sb, "creatures", 0, 512, "creatures");
    const ProcessResult q = sb.cli({"render", "--db", u8(cre), "--site-plan", "1", "--out", u8(sb.file("c.png"))});
    CHECK(q.exit_code == 3);
}

TEST_CASE("cli P6-09 13, 15: a kit or tuning that fails its data check stops generate with the golden's message") {
    P609_CLI_REQUIRE_INTEGRATED();
    Sandbox sb;
    const auto append = [&](const fs::path& file, const std::string& line) {
        // T-23: the shipped files are flat `field = value` lines; a later duplicate key is a TOML error, so the field's
        // line is replaced
        std::string out;
        const std::string key = line.substr(0, line.find(' '));
        for (const std::string& l : ps::file_lines(u8(file), true)) out += (l.rfind(key + " ", 0) == 0 || l.rfind(key + "=", 0) == 0 ? line : l) + "\n";
        std::ofstream(file, std::ios::binary | std::ios::trunc) << out;
    };
    {
        const fs::path root = sb.file("root-kit");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        append(root / "structure_kits" / "mine.toml", "gap_min = 0");   // 13: families 2 and 5 need gap_min >= 1 (the shipped mine has extent 0; L-15)
        auto args = gen_args(sb, "kit", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("'structure_kit.mine': mine without drifts") != std::string::npos, r.err);
    }
    {
        const fs::path root = sb.file("root-order");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        append(root / "derive" / "structures.toml", "burrow_mouth_min = 20");   // 15 structures_order: above burrow_mouth_max 16 (L-15)
        auto args = gen_args(sb, "order", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("structures: ") != std::string::npos, r.err);
    }
    {
        // ruling R2-1: great_min is in 0 to 64 (T-31; shipped 12, 0 switches the rule off). The loader's range message
        // is P6-05 8's, whose words this test does not fix: it must name the field
        const fs::path root = sb.file("root-great-min");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        append(root / "derive" / "structures.toml", "great_min = 65");
        auto args = gen_args(sb, "great-min", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("great_min") != std::string::npos, r.err);
    }
    {
        // ruling R3-2: great_rank is in 0 to 1 (shipped 1 since R4-1); the range message must name the field
        const fs::path root = sb.file("root-great-rank");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        append(root / "derive" / "structures.toml", "great_rank = 2");
        auto args = gen_args(sb, "great-rank", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("great_rank") != std::string::npos, r.err);
    }
    {
        // ruling R3-2: great_rank is required: a tuning file without its line stops generate, naming the field
        const fs::path root = sb.file("root-no-great-rank");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        const fs::path file = root / "derive" / "structures.toml";
        std::string out;
        bool had = false;
        for (const std::string& l : ps::file_lines(u8(file), true)) {
            if (l.rfind("great_rank", 0) == 0) {
                had = true;
                continue;
            }
            out += l + "\n";
        }
        REQUIRE(had);   // the shipped file carries the field
        std::ofstream(file, std::ios::binary | std::ios::trunc) << out;
        auto args = gen_args(sb, "no-great-rank", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("great_rank") != std::string::npos, r.err);
    }
    for (const char* value : {"0", "9"}) {
        // ruling R4-2: great_count is in 1 to 8 (shipped 3); the range message must name the field
        CAPTURE(value);
        const fs::path root = sb.file(std::string("root-great-count-") + value);
        fs::copy(game_data(), root, fs::copy_options::recursive);
        const fs::path file = root / "derive" / "structures.toml";
        std::string out;
        bool had = false;
        for (const std::string& l : ps::file_lines(u8(file), true)) {
            if (l.rfind("great_count", 0) == 0) {
                had = true;
                out += std::string("great_count = ") + value + "\n";
                continue;
            }
            out += l + "\n";
        }
        REQUIRE(had);   // the shipped file carries the field
        std::ofstream(file, std::ios::binary | std::ios::trunc) << out;
        auto args = gen_args(sb, std::string("great-count-") + value, root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("great_count") != std::string::npos, r.err);
    }
    {
        // ruling R4-2: great_count is required: a tuning file without its line stops generate, naming the field
        const fs::path root = sb.file("root-no-great-count");
        fs::copy(game_data(), root, fs::copy_options::recursive);
        const fs::path file = root / "derive" / "structures.toml";
        std::string out;
        bool had = false;
        for (const std::string& l : ps::file_lines(u8(file), true)) {
            if (l.rfind("great_count", 0) == 0) {
                had = true;
                continue;
            }
            out += l + "\n";
        }
        REQUIRE(had);
        std::ofstream(file, std::ios::binary | std::ios::trunc) << out;
        auto args = gen_args(sb, "no-great-count", root, 0, 512, "");
        args.insert(args.begin(), "generate");
        const ProcessResult r = sb.cli(args);
        CHECK(r.exit_code != EXIT_OK);
        CHECK_MESSAGE(r.err.find("great_count") != std::string::npos, r.err);
    }
}

}  // TEST_SUITE
