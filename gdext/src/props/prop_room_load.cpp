// V3D-11a 2: the props, loaded at run time with GLTFDocument and GLTFState
// (no editor import, nothing written beside the source file).

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/gltf_document.hpp>
#include <godot_cpp/classes/gltf_state.hpp>
#include <godot_cpp/classes/importer_mesh.hpp>
#include <godot_cpp/classes/importer_mesh_instance3d.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "props/prop_room.hpp"

namespace unmapped {

namespace {

godot::String g(const std::string& text) { return godot::String::utf8(text.c_str(), static_cast<int64_t>(text.size())); }

std::string u8(const godot::String& text) {
    const godot::CharString c = text.utf8();
    return {c.get_data(), static_cast<std::size_t>(c.length())};
}

struct Part {
    godot::Ref<godot::Mesh> mesh;
    godot::Transform3D xf;     // in the prop's own space (the file's scene root)
    std::string name;
    std::vector<godot::Ref<godot::Material>> overrides;
};

void collect(godot::Node* node, const godot::Transform3D& parent, bool root, std::vector<Part>& out) {
    godot::Transform3D xf = parent;
    if (auto* n3 = godot::Object::cast_to<godot::Node3D>(node); n3 != nullptr && !root) {
        xf = parent * n3->get_transform();
    }
    if (auto* mi = godot::Object::cast_to<godot::MeshInstance3D>(node); mi != nullptr && mi->get_mesh().is_valid()) {
        Part p;
        p.mesh = mi->get_mesh();
        p.xf = xf;
        p.name = u8(node->get_name());
        for (int32_t s = 0; s < p.mesh->get_surface_count(); ++s) {
            p.overrides.push_back(mi->get_surface_override_material(s));
        }
        out.push_back(p);
    } else if (auto* imi = godot::Object::cast_to<godot::ImporterMeshInstance3D>(node); imi != nullptr && imi->get_mesh().is_valid()) {
        Part p;
        p.mesh = imi->get_mesh()->get_mesh();
        p.xf = xf;
        p.name = u8(node->get_name());
        if (p.mesh.is_valid()) {
            out.push_back(p);
        }
    }
    for (int32_t c = 0; c < static_cast<int32_t>(node->get_child_count()); ++c) {
        collect(node->get_child(c), xf, false, out);
    }
}

bool is_hull(const std::string& name) {
    return name.find("-convcolonly") != std::string::npos || name.find("_convcolonly") != std::string::npos;
}

// The level of "<anything>_LOD<k>" (k 0 to 9), or -1.
int lod_of(const std::string& name) {
    const std::size_t at = name.rfind("_LOD");
    if (at == std::string::npos || at + 5 != name.size() || name[at + 4] < '0' || name[at + 4] > '9') {
        return -1;
    }
    return name[at + 4] - '0';
}

void add_points(const Part& part, godot::PackedVector3Array& points) {
    for (int32_t s = 0; s < part.mesh->get_surface_count(); ++s) {
        const godot::Array arrays = part.mesh->surface_get_arrays(s);
        const godot::PackedVector3Array v = arrays[godot::Mesh::ARRAY_VERTEX];
        for (int64_t i = 0; i < v.size(); ++i) {
            points.push_back(part.xf.xform(v[i]));
        }
    }
}

// One convex shape of the points (Mesh::create_convex_shape with clean: the
// hull's own vertices).
godot::Ref<godot::ConvexPolygonShape3D> hull_of(const godot::PackedVector3Array& points) {
    godot::Ref<godot::ArrayMesh> m;
    m.instantiate();
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = points;
    m->add_surface_from_arrays(godot::Mesh::PRIMITIVE_POINTS, arrays);
    return m->create_convex_shape(true, false);
}

long count_triangles(const std::vector<const Part*>& parts) {
    long n = 0;
    for (const Part* p : parts) {
        const godot::Ref<godot::ArrayMesh> am = p->mesh;
        for (int32_t s = 0; s < p->mesh->get_surface_count(); ++s) {
            if (am.is_valid()) {
                const int32_t idx = am->surface_get_array_index_len(s);
                n += (idx > 0 ? idx : am->surface_get_array_len(s)) / 3;
            } else {
                const godot::Array a = p->mesh->surface_get_arrays(s);
                const godot::PackedInt32Array idx = a[godot::Mesh::ARRAY_INDEX];
                const godot::PackedVector3Array v = a[godot::Mesh::ARRAY_VERTEX];
                n += static_cast<long>((idx.size() > 0 ? idx.size() : v.size()) / 3);
            }
        }
    }
    return n;
}

}  // namespace

int PropRoom::load_folder(const std::string& folder, bool reference) {
    const godot::PackedStringArray dirs = godot::DirAccess::get_directories_at(g(folder));
    std::vector<std::string> names;
    for (int64_t i = 0; i < dirs.size(); ++i) {
        names.push_back(u8(dirs[i]));
    }
    std::sort(names.begin(), names.end());
    int found = 0;
    for (const std::string& name : names) {
        const std::string base = folder + "/" + name + "/" + name;
        std::string path;
        if (godot::FileAccess::file_exists(g(base + ".glb"))) {
            path = base + ".glb";
        } else if (reference && godot::FileAccess::file_exists(g(base + ".gltf"))) {
            path = base + ".gltf";
        } else {
            continue;  // 2.1: no prop here, no message
        }
        ++found;
        if (!load_prop(name, path, reference)) {
            ++failed_;
        }
    }
    return found;
}

bool PropRoom::load_prop(const std::string& name, const std::string& path, bool reference) {
    godot::Ref<godot::GLTFDocument> doc;
    doc.instantiate();
    godot::Ref<godot::GLTFState> state;
    state.instantiate();
    const godot::Error err = doc->append_from_file(g(path), state);
    if (err != godot::OK) {
        godot::UtilityFunctions::printerr("PropRoom: ", g(name), ": ", g(path), " did not load: ", godot::UtilityFunctions::error_string(err));
        return false;
    }
    godot::Node* scene = doc->generate_scene(state);
    if (scene == nullptr) {
        godot::UtilityFunctions::printerr("PropRoom: ", g(name), ": ", g(path), " did not load: no scene");
        return false;
    }
    std::vector<Part> parts;
    collect(scene, godot::Transform3D(), true, parts);
    memdelete(scene);

    // 2.3: levels by name, hull nodes, the rest shown at every level.
    std::vector<const Part*> hulls;
    std::vector<std::vector<const Part*>> levels;
    std::vector<const Part*> plain_parts;
    for (const Part& p : parts) {
        if (is_hull(p.name)) {
            hulls.push_back(&p);
            continue;
        }
        const int k = lod_of(p.name);
        if (k < 0) {
            plain_parts.push_back(&p);
            continue;
        }
        if (static_cast<int>(levels.size()) <= k) {
            levels.resize(static_cast<std::size_t>(k) + 1);
        }
        levels[static_cast<std::size_t>(k)].push_back(&p);
    }
    // Missing levels (a file with LOD0 and LOD2 only) are dropped.
    levels.erase(std::remove_if(levels.begin(), levels.end(), [](const std::vector<const Part*>& l) { return l.empty(); }), levels.end());
    if (levels.empty()) {
        levels.emplace_back();
    }
    for (auto& l : levels) {
        l.insert(l.end(), plain_parts.begin(), plain_parts.end());
    }
    if (levels[0].empty()) {
        godot::UtilityFunctions::printerr("PropRoom: ", g(name), ": ", g(path), " did not load: no mesh");
        return false;
    }

    Prop prop;
    prop.name = name;
    prop.reference = reference;
    // 2.4: the JSON beside the file.
    std::optional<props::PropClass> given;
    godot::Dictionary tris;
    {
        const std::string jpath = path.substr(0, path.rfind('.')) + ".json";
        if (godot::FileAccess::file_exists(g(jpath))) {
            godot::Ref<godot::JSON> json;
            json.instantiate();
            if (json->parse(godot::FileAccess::get_file_as_string(g(jpath))) == godot::OK && json->get_data().get_type() == godot::Variant::DICTIONARY) {
                const godot::Dictionary d = json->get_data();
                if (d.has("class") && d["class"].get_type() == godot::Variant::STRING) {
                    given = props::parse_class(u8(d["class"]));
                }
                if (d.has("held") && d["held"].get_type() == godot::Variant::BOOL) {
                    prop.held = static_cast<bool>(d["held"]);
                }
                if (d.has("triangles") && d["triangles"].get_type() == godot::Variant::DICTIONARY) {
                    tris = d["triangles"];
                }
            }
        }
    }

    auto* body = memnew(godot::RigidBody3D);
    body->set_name(g(name));
    body->set_freeze_mode(godot::RigidBody3D::FREEZE_MODE_KINEMATIC);
    bool have_box = false;
    for (std::size_t k = 0; k < levels.size(); ++k) {
        auto* level = memnew(godot::Node3D);
        level->set_name(godot::String("LOD") + godot::String::num_int64(static_cast<int64_t>(k)));
        level->set_visible(k == 0);
        body->add_child(level);
        for (const Part* p : levels[k]) {
            auto* mi = memnew(godot::MeshInstance3D);
            mi->set_name(g(p->name));
            mi->set_mesh(p->mesh);
            mi->set_transform(p->xf);
            for (std::size_t s = 0; s < p->overrides.size(); ++s) {
                if (p->overrides[s].is_valid()) {
                    mi->set_surface_override_material(static_cast<int32_t>(s), p->overrides[s]);
                }
            }
            level->add_child(mi);
            if (k == 0) {
                const godot::AABB b = p->xf.xform(p->mesh->get_aabb());
                prop.box = have_box ? prop.box.merge(b) : b;
                have_box = true;
            }
        }
        prop.levels.push_back(level);
        const godot::String key = godot::String("LOD") + godot::String::num_int64(static_cast<int64_t>(k));
        const godot::Variant t = tris.get(key, godot::Variant());
        if (t.get_type() == godot::Variant::INT || t.get_type() == godot::Variant::FLOAT) {
            prop.triangles.push_back(static_cast<long>(static_cast<int64_t>(t)));
        } else {
            prop.triangles.push_back(count_triangles(levels[k]));
        }
    }
    // 4.2: the hull nodes' shapes, else one hull of LOD 0.
    for (const Part* h : hulls) {
        godot::PackedVector3Array pts;
        add_points(*h, pts);
        if (pts.size() < 4) {
            continue;
        }
        auto* cs = memnew(godot::CollisionShape3D);
        cs->set_name(g(h->name));
        cs->set_shape(hull_of(pts));
        body->add_child(cs);
        ++prop.shapes;
    }
    if (prop.shapes == 0) {
        godot::PackedVector3Array pts;
        for (const Part* p : levels[0]) {
            add_points(*p, pts);
        }
        auto* cs = memnew(godot::CollisionShape3D);
        cs->set_name("FallbackHull");
        cs->set_shape(hull_of(pts));
        body->add_child(cs);
    }
    const godot::Vector3 size = prop.box.size;
    const float longest = std::max({size.x, size.y, size.z});
    prop.cls = props::class_of(given, static_cast<double>(longest));
    body->set_mass(static_cast<float>(props::prop_mass(static_cast<double>(size.x), static_cast<double>(size.y), static_cast<double>(size.z))));
    body->set_use_continuous_collision_detection(longest < 0.6f);
    // The hulls' points are in the prop's own space (shapes at the origin),
    // and Godot's automatic centre of mass is the mean of the shapes'
    // origins: the file's origin, which is the grip for a held prop (a jug's
    // handle). The centre of LOD 0's box stands in for it.
    body->set_center_of_mass_mode(godot::RigidBody3D::CENTER_OF_MASS_MODE_CUSTOM);
    body->set_center_of_mass(prop.box.get_center());
    prop.body = body;
    props_root_->add_child(body);
    props_.push_back(prop);
    if (reference) {
        ++loaded_refs_;
    } else {
        ++loaded_props_;
    }
    return true;
}

}  // namespace unmapped
