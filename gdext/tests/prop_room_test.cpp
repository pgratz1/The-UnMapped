// V3D-11a 6.1: the prop room's plain-C++ core (props/prop_room_core.hpp):
// the layout of 3.2, the grab choice of 4.3, the LOD cycle, the mass rule,
// the release velocity mean, and the options and summary line.

#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

#include "props/prop_room_core.hpp"

using namespace unmapped::props;

namespace {

PropSpec spec(const std::string& name, double w, double d, PropClass c, bool held = false, bool ref = false) {
    PropSpec p;
    p.name = name;
    p.width = w;
    p.depth = d;
    p.cls = c;
    p.held = held;
    p.reference = ref;
    return p;
}

bool overlap(const PropSpec& a, const Place& pa, const PropSpec& b, const Place& pb) {
    if (pa.surface != pb.surface) {
        return false;  // a table prop and a floor prop never share a level
    }
    const bool x = std::abs(pa.x - pb.x) < (a.width + b.width) / 2.0;
    const bool z = std::abs(pa.z - pb.z) < (a.depth + b.depth) / 2.0;
    return x && z;
}

Box box(double x0, double y0, double z0, double x1, double y1, double z1) { return Box{{x0, y0, z0}, {x1, y1, z1}}; }

}  // namespace

TEST_CASE("V3D-11a U1 class rule: the file's class, else by the longest side") {
    CHECK(class_of(PropClass::held, 2.0) == PropClass::held);
    CHECK(class_of(std::nullopt, 0.59) == PropClass::small);
    CHECK(class_of(std::nullopt, 0.6) == PropClass::furniture);
    CHECK(parse_class("furniture") == PropClass::furniture);
    CHECK_FALSE(parse_class("chair").has_value());
}

TEST_CASE("V3D-11a U2 layout: tables in name order, 0.5 m apart, furniture 1.5 m apart, no overlap") {
    std::vector<PropSpec> props;
    props.push_back(spec("jug", 0.2, 0.2, PropClass::small, true));
    props.push_back(spec("bed", 1.0, 2.0, PropClass::furniture));
    props.push_back(spec("axe", 0.25, 0.1, PropClass::held, true));
    props.push_back(spec("sword", 1.1, 0.2, PropClass::held, true));
    props.push_back(spec("stool", 0.4, 0.4, PropClass::furniture));
    props.push_back(spec("barrel", 0.7, 0.7, PropClass::furniture));
    props.push_back(spec("cart", 2.6, 1.3, PropClass::furniture));
    props.push_back(spec("ref_bowl", 0.25, 0.25, PropClass::small, false, true));
    props.push_back(spec("ref_barrel", 0.8, 0.8, PropClass::furniture, false, true));
    for (int i = 0; i < 30; ++i) {
        props.push_back(spec("zcup_" + std::to_string(10 + i), 0.12, 0.12, PropClass::small));
    }
    const Layout l = layout_room(props);
    REQUIRE(l.places.size() == props.size());
    // Table props on tables, furniture on the floor.
    CHECK(l.places[0].surface == doctest::Approx(TABLE_HEIGHT));
    CHECK(l.places[1].surface == 0.0);
    CHECK(l.places[1].table == -1);
    CHECK(l.places[7].table >= 0);
    // Name order along a table: axe before jug before sword.
    CHECK(l.places[2].x < l.places[0].x);
    CHECK(l.places[0].x < l.places[3].x);
    CHECK(l.places[0].x - l.places[2].x == doctest::Approx(TABLE_PITCH));
    // The sword is wider than the pitch: its box keeps the clearance.
    CHECK(l.places[3].x - l.places[0].x >= (0.2 + 1.1) / 2.0 + TABLE_CLEAR - 1e-9);
    // The reference stands on a table of its own, the last one.
    REQUIRE(l.places[7].table >= 0);
    CHECK(l.tables[static_cast<std::size_t>(l.places[7].table)].reference);
    CHECK(l.places[7].table == static_cast<int>(l.tables.size()) - 1);
    // Furniture: name order (barrel, bed, cart, stool), 1.5 m or more apart; the reference last.
    CHECK(l.places[5].x < l.places[1].x);
    CHECK(l.places[1].x - l.places[5].x == doctest::Approx(FLOOR_PITCH));
    CHECK(l.places[6].x - l.places[1].x == doctest::Approx((1.0 + 2.6) / 2.0 + FLOOR_CLEAR));
    CHECK(l.places[8].table == -1);
    // Everything inside the room; tables hold their props; no two boxes overlap.
    for (std::size_t i = 0; i < props.size(); ++i) {
        CHECK(std::abs(l.places[i].x) + props[i].width / 2.0 <= ROOM_X / 2.0);
        CHECK(std::abs(l.places[i].z) + props[i].depth / 2.0 <= ROOM_Z / 2.0);
        if (l.places[i].table >= 0) {
            const Table& t = l.tables[static_cast<std::size_t>(l.places[i].table)];
            CHECK(l.places[i].x - props[i].width / 2.0 >= t.x0 - 1e-9);
            CHECK(l.places[i].x + props[i].width / 2.0 <= t.x1 + 1e-9);
            CHECK(l.places[i].z == doctest::Approx(t.z));
        }
        for (std::size_t j = i + 1; j < props.size(); ++j) {
            CHECK_MESSAGE(!overlap(props[i], l.places[i], props[j], l.places[j]), props[i].name, " and ", props[j].name);
        }
    }
    // Tables do not overlap and stay within the row.
    for (std::size_t i = 0; i < l.tables.size(); ++i) {
        CHECK(l.tables[i].x0 >= ROW_X_MIN - 1e-9);
        CHECK(l.tables[i].x1 - l.tables[i].x0 <= TABLE_MAX_LENGTH + 1.2);
        for (std::size_t j = i + 1; j < l.tables.size(); ++j) {
            if (l.tables[i].z == l.tables[j].z) {
                CHECK((l.tables[i].x1 <= l.tables[j].x0 || l.tables[j].x1 <= l.tables[i].x0));
            }
        }
    }
}

TEST_CASE("V3D-11a U3 grab choice: the nearest box within reach, else the ray") {
    const std::vector<Box> boxes = {box(0, 0, 0, 1, 1, 1), box(2, 0, 0, 3, 1, 1), box(0, 0, -5, 1, 1, -4)};
    // Within reach of the first (0.1 m above it).
    GrabChoice g = choose_grab(boxes, {0.5, 1.1, 0.5}, {0.5, 1.1, 0.5}, {0, 0, -1});
    CHECK(g.index == 0);
    CHECK_FALSE(g.far);
    CHECK(g.distance == doctest::Approx(0.1));
    // Between two: the nearer wins.
    g = choose_grab(boxes, {1.9, 0.5, 0.5}, {1.9, 0.5, 0.5}, {0, 1, 0});
    CHECK(g.index == 1);
    // Out of reach (0.13 m): the ray decides; the third box is 3.9 m along -Z.
    g = choose_grab(boxes, {0.5, 0.5, -3.1}, {0.5, 0.5, -3.1}, {0, 0, -1});
    CHECK(g.index == 2);
    CHECK(g.far);
    CHECK(g.distance == doctest::Approx(0.9));
    g = choose_grab(boxes, {0.5, 1.13, 0.5}, {0.5, 1.13, 0.5}, {0, 1, 0});
    CHECK(g.index == -1);
    // A hit beyond 6 m is no hit.
    g = choose_grab(boxes, {0.5, 0.5, 3.0}, {0.5, 0.5, 3.0}, {0, 0, -1});
    CHECK(g.index == 0);
    CHECK(g.distance == doctest::Approx(2.0));
    g = choose_grab(boxes, {0.5, 0.5, 7.5}, {0.5, 0.5, 7.5}, {0, 0, -1});
    CHECK(g.index == -1);
    // Inside two boxes: the nearer centre.
    const std::vector<Box> nested = {box(-1, -1, -1, 1, 1, 1), box(0.5, -0.1, -0.1, 0.7, 0.1, 0.1)};
    g = choose_grab(nested, {0.6, 0, 0}, {0.6, 0, 0}, {0, 0, -1});
    CHECK(g.index == 1);
}

TEST_CASE("V3D-11a U4 LOD cycle") {
    CHECK(next_lod(0, 3) == 1);
    CHECK(next_lod(1, 3) == 2);
    CHECK(next_lod(2, 3) == 0);
    CHECK(next_lod(0, 1) == 0);
    CHECK(label_text("jug", 2000, 1, false) == "jug\n2000 triangles LOD1");
    CHECK(label_text("bowl", -1, 0, true) == "bowl\n? triangles LOD0\nreference");
}

TEST_CASE("V3D-11a U5 mass: 400 kg/m3 of the box, 0.1 to 80 kg") {
    CHECK(prop_mass(0.2, 0.2, 0.2) == doctest::Approx(3.2));
    CHECK(prop_mass(0.01, 0.01, 0.01) == doctest::Approx(MASS_MIN));
    CHECK(prop_mass(2.0, 1.0, 1.0) == doctest::Approx(MASS_MAX));
}

TEST_CASE("V3D-11a U6 release velocity: the mean of the last 5 frames") {
    VelocityWindow w;
    CHECK(w.linear().x == 0.0);
    w.push({1, 0, 0}, {0, 2, 0});
    w.push({3, 0, 0}, {0, 4, 0});
    CHECK(w.linear().x == doctest::Approx(2.0));
    CHECK(w.angular().y == doctest::Approx(3.0));
    for (int i = 0; i < 5; ++i) {
        w.push({10, 1, 0}, {0, 0, 1});
    }
    CHECK(w.size() == 5);
    CHECK(w.linear().x == doctest::Approx(10.0));
    CHECK(w.linear().y == doctest::Approx(1.0));
    CHECK(w.angular().z == doctest::Approx(1.0));
    w.push({0, 1, 0}, {0, 0, 1});
    CHECK(w.linear().x == doctest::Approx(8.0));
    w.clear();
    CHECK(w.size() == 0);
}

TEST_CASE("V3D-11a U7 options and the summary line") {
    PropRoomOptions o = parse_prop_room_options({"/p", "--refs", "/r1", "--vr", "--refs", "/r2"});
    CHECK(o.errors.empty());
    CHECK(o.folder == "/p");
    CHECK(o.refs == std::vector<std::string>{"/r1", "/r2"});
    CHECK(o.vr);
    o = parse_prop_room_options({"/p", "--screenshot", "/s.png", "--at", "0", "1.6", "2", "--look-at", "0", "1", "-5"});
    CHECK(o.errors.empty());
    REQUIRE(o.at.has_value());
    CHECK((*o.at)[1] == doctest::Approx(1.6));
    CHECK((*o.look_at)[2] == doctest::Approx(-5.0));
    CHECK_FALSE(parse_prop_room_options({}).errors.empty());
    CHECK_FALSE(parse_prop_room_options({"relative"}).errors.empty());
    CHECK_FALSE(parse_prop_room_options({"/p", "--screenshot", "/s.png", "--vr"}).errors.empty());
    CHECK_FALSE(parse_prop_room_options({"/p", "--at", "1", "2"}).errors.empty());
    CHECK_FALSE(parse_prop_room_options({"/p", "--bogus"}).errors.empty());

    PropsSummary s;
    s.props = 30;
    s.refs = 4;
    s.failed = 1;
    s.grabs = 7;
    s.runtime = "SteamVR/OpenXR 2.1";
    for (int i = 0; i < 99; ++i) {
        s.frame_s.push_back(1.0 / 90.0);
    }
    s.frame_s.push_back(1.0 / 45.0);
    CHECK(props_summary_line(s) ==
          "UNMAPPED-PROPS v1 props=30 refs=4 failed=1 grabs=7 frames=100 fps_avg=89.1 fps_p1=90.0 runtime=\"SteamVR/OpenXR 2.1\"");
    s.frame_s.clear();
    CHECK(props_summary_line(s) == "UNMAPPED-PROPS v1 props=30 refs=4 failed=1 grabs=7 frames=0 fps_avg=0.0 fps_p1=0.0 runtime=\"SteamVR/OpenXR 2.1\"");
}
