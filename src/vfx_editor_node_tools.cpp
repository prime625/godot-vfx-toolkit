#include "vfx_editor_node.h"
#include "vfx_gltf_exporter.h"
#include "vfx_texture_painter.h"
#include "vfx_primitives.h"
#include <godot_cpp/variant/utility_functions.hpp>
#include <algorithm>

using namespace godot;

// ============================================================================
// EXPORT
// ============================================================================
bool VFXEditorNode::export_glb(const String& filepath) {
    Ref<VFXGLTFExporter> exporter;
    exporter.instantiate();

    // If we have a scene with multiple nodes, export the full scene tree
    if (scene.is_valid() && scene->get_root().is_valid()) {
        Array all_nodes = scene->flatten_tree();
        if (all_nodes.size() > 1) {
            return exporter->export_scene_glb(scene, filepath);
        }
    }

    // Fallback to single mesh export
    return exporter->export_glb(mesh, skeleton, filepath);
}

bool VFXEditorNode::export_glb_animated(const String& filepath, int clip_idx) {
    Ref<VFXGLTFExporter> exporter;
    exporter.instantiate();

    // If we have a scene with multiple nodes, export the full scene tree with all animations
    if (scene.is_valid() && scene->get_root().is_valid()) {
        Array all_nodes = scene->flatten_tree();
        if (all_nodes.size() > 1) {
            return exporter->export_scene_glb(scene, filepath);
        }
    }

    // Fallback to single mesh animated export
    return exporter->export_glb_animated(mesh, skeleton, animator, clip_idx, filepath);
}


bool VFXEditorNode::export_vat(const String& filepath, int frame_count, float fps) {
    Ref<VFXGLTFExporter> exporter;
    exporter.instantiate();
    return exporter->export_vat_glb(mesh, skin, frame_count, fps, filepath);
}

// ============================================================================
// DEMO
// ============================================================================
void VFXEditorNode::create_demo_cube() {
    Ref<VFXMesh> m;
    m.instantiate();

    float s = 0.5f;
    int v[8];
    v[0] = m->add_vertex(Vector3(-s, -s, -s), Vector2(0, 0));
    v[1] = m->add_vertex(Vector3( s, -s, -s), Vector2(1, 0));
    v[2] = m->add_vertex(Vector3( s,  s, -s), Vector2(1, 1));
    v[3] = m->add_vertex(Vector3(-s,  s, -s), Vector2(0, 1));
    v[4] = m->add_vertex(Vector3(-s, -s,  s), Vector2(0, 0));
    v[5] = m->add_vertex(Vector3( s, -s,  s), Vector2(1, 0));
    v[6] = m->add_vertex(Vector3( s,  s,  s), Vector2(1, 1));
    v[7] = m->add_vertex(Vector3(-s,  s,  s), Vector2(0, 1));

    m->add_triangle(v[0], v[1], v[2]);
    m->add_triangle(v[0], v[2], v[3]);
    m->add_triangle(v[5], v[4], v[7]);
    m->add_triangle(v[5], v[7], v[6]);
    m->add_triangle(v[3], v[2], v[6]);
    m->add_triangle(v[3], v[6], v[7]);
    m->add_triangle(v[4], v[5], v[1]);
    m->add_triangle(v[4], v[1], v[0]);
    m->add_triangle(v[1], v[5], v[6]);
    m->add_triangle(v[1], v[6], v[2]);
    m->add_triangle(v[4], v[0], v[3]);
    m->add_triangle(v[4], v[3], v[7]);

    m->recalculate_normals();
    m->link_twins();
    set_vfx_mesh(m);
}

void VFXEditorNode::create_demo_character() {
    create_demo_cube();
    create_mixamo_skeleton();
    auto_weight();

    Ref<VFXAnimator> anim;
    anim.instantiate();
    int clip = anim->create_clip("idle", 2.0f, 30.0f);

    int hips_curve = anim->add_curve(clip, "hips_pos", 0, false, false);
    anim->add_keyframe_vector(clip, hips_curve, 0.0f, Vector3(0, 1.0f, 0), VFXAnimator::INTERP_LINEAR);
    anim->add_keyframe_vector(clip, hips_curve, 1.0f, Vector3(0, 1.05f, 0), VFXAnimator::INTERP_LINEAR);
    anim->add_keyframe_vector(clip, hips_curve, 2.0f, Vector3(0, 1.0f, 0), VFXAnimator::INTERP_LINEAR);

    set_vfx_animator(anim);
}

// ============================================================================
// PRIMITIVES (Blender-style "Add > Mesh")
// ============================================================================
void VFXEditorNode::create_primitive(int primitive_type, const Dictionary& params) {
    Ref<VFXMesh> m = VFXPrimitives::create(primitive_type, params);
    if (m.is_null()) return;

    last_primitive_type = primitive_type;
    last_primitive_params = params;
    last_primitive_node = Ref<VFXSceneNode>();
    last_primitive_target_scene = false;

    set_vfx_mesh(m);
}

Ref<VFXSceneNode> VFXEditorNode::add_primitive_to_scene(int primitive_type, const Dictionary& params,
                                                        const Ref<VFXSceneNode>& parent) {
    // No scene yet -> fall back to creating on the editor's own mesh.
    if (scene.is_null()) {
        create_primitive(primitive_type, params);
        return Ref<VFXSceneNode>();
    }

    Ref<VFXSceneNode> node = scene->add_primitive(primitive_type, params, parent);
    if (node.is_null()) return Ref<VFXSceneNode>();

    last_primitive_type = primitive_type;
    last_primitive_params = params;
    last_primitive_node = node;
    last_primitive_target_scene = true;

    set_active_scene_node(node);
    mark_scene_dirty();
    return node;
}

void VFXEditorNode::update_last_primitive(const Dictionary& params) {
    if (last_primitive_type < 0) return;

    // Merge the overrides over the parameters the primitive was created with.
    Dictionary merged = last_primitive_params;
    Array keys = params.keys();
    for (int i = 0; i < keys.size(); i++) {
        merged[keys[i]] = params[keys[i]];
    }
    last_primitive_params = merged;

    Ref<VFXMesh> m = VFXPrimitives::create(last_primitive_type, merged);
    if (m.is_null()) return;

    if (last_primitive_target_scene && last_primitive_node.is_valid()) {
        last_primitive_node->set_mesh(m);
        mark_scene_dirty();
    } else {
        set_vfx_mesh(m);
    }
}

bool VFXEditorNode::has_last_primitive() const {
    return last_primitive_type >= 0;
}

int VFXEditorNode::get_last_primitive_type() const {
    return last_primitive_type;
}

Dictionary VFXEditorNode::get_last_primitive_params() const {
    return last_primitive_params;
}

// ============================================================================
// MODELING (legacy face-0)
// ============================================================================
void VFXEditorNode::extrude_selected_face(float distance) {
    if (mesh.is_null()) return;
    mesh->extrude_face(0, distance);
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::inset_selected_face(float amount) {
    if (mesh.is_null()) return;
    mesh->inset_face(0, amount);
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::delete_selected_face() {
    if (mesh.is_null()) return;
    mesh->delete_face(0);
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::subdivide_selected_face() {
    if (mesh.is_null()) return;
    mesh->subdivide_face(0);
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::flip_normals() {
    if (mesh.is_null()) return;
    mesh->flip_all_normals();
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::mesh_cleanup() {
    if (mesh.is_null()) return;
    mesh->cleanup();
    if (auto_update) _update_godot_mesh();
}

// ============================================================================
// MODELING (selection-aware)
// ============================================================================
void VFXEditorNode::extrude_selection(float distance) {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_FACE && !selected_faces.empty()) {
        std::vector<int> faces(selected_faces.begin(), selected_faces.end());
        for (int f : faces) {
            if (f >= 0 && f < mesh->get_face_count() && !mesh->get_faces()[f]->deleted)
                mesh->extrude_face(f, distance);
        }
        clear_selection();
    } else if (edit_mode == MODE_EDGE && !selected_edges.empty()) {
        std::vector<int> edges(selected_edges.begin(), selected_edges.end());
        for (int e : edges) {
            if (e >= 0 && e < mesh->get_edge_count() && !mesh->get_edges()[e]->deleted)
                mesh->bevel_edge(e, distance);
        }
        clear_selection();
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::inset_selection(float amount) {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_FACE && !selected_faces.empty()) {
        std::vector<int> faces(selected_faces.begin(), selected_faces.end());
        for (int f : faces) {
            if (f >= 0 && f < mesh->get_face_count() && !mesh->get_faces()[f]->deleted)
                mesh->inset_face(f, amount);
        }
        clear_selection();
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::delete_selection() {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_FACE && !selected_faces.empty()) {
        std::vector<int> faces(selected_faces.begin(), selected_faces.end());
        for (int f : faces) {
            if (f >= 0 && f < mesh->get_face_count() && !mesh->get_faces()[f]->deleted)
                mesh->delete_face(f);
        }
        clear_selection();
    } else if (edit_mode == MODE_EDGE && !selected_edges.empty()) {
        std::vector<int> edges(selected_edges.begin(), selected_edges.end());
        for (int e : edges) {
            if (e >= 0 && e < mesh->get_edge_count() && !mesh->get_edges()[e]->deleted)
                mesh->dissolve_edge(e);
        }
        clear_selection();
    } else if (edit_mode == MODE_VERTEX && !selected_vertices.empty()) {
        std::vector<int> verts(selected_vertices.begin(), selected_vertices.end());
        for (int v : verts) {
            if (v >= 0 && v < mesh->get_vertex_count() && !mesh->get_vertices()[v]->deleted)
                mesh->dissolve_vertex(v);
        }
        clear_selection();
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::subdivide_selection() {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_FACE && !selected_faces.empty()) {
        std::vector<int> faces(selected_faces.begin(), selected_faces.end());
        for (int f : faces) {
            if (f >= 0 && f < mesh->get_face_count() && !mesh->get_faces()[f]->deleted)
                mesh->subdivide_face(f);
        }
        clear_selection();
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::bevel_selection(float amount) {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_EDGE && !selected_edges.empty()) {
        std::vector<int> edges(selected_edges.begin(), selected_edges.end());
        for (int e : edges) {
            if (e >= 0 && e < mesh->get_edge_count() && !mesh->get_edges()[e]->deleted)
                mesh->bevel_edge(e, amount);
        }
        clear_selection();
    } else if (edit_mode == MODE_VERTEX && !selected_vertices.empty()) {
        std::vector<int> verts(selected_vertices.begin(), selected_vertices.end());
        for (int v : verts) {
            if (v >= 0 && v < mesh->get_vertex_count() && !mesh->get_vertices()[v]->deleted)
                mesh->bevel_vertex(v, amount);
        }
        clear_selection();
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::knife_selection(const Vector3& p0, const Vector3& p1) {
    if (mesh.is_null()) return;
    if (edit_mode == MODE_FACE && selected_face >= 0) {
        Transform3D inv = _get_active_mesh_transform().affine_inverse();
        mesh->knife_cut_face(selected_face, inv.xform(p0), inv.xform(p1));
        selected_face = -1;
    }
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

// Join selected static mesh objects into the active mesh object. Geometry is
// transformed from each source object's world space into the active object's
// local space before it is appended, so the joined result does not jump.
// This first implementation intentionally rejects skinned objects and
// multi-material joins: both require per-object skeleton/material-slot
// remapping, which this single-mesh data model does not currently represent.
bool VFXEditorNode::join_selected_objects() {
    if (edit_mode != MODE_OBJECT || scene.is_null() || active_scene_node.is_null())
        return false;
    if (selected_scene_nodes.size() < 2 || active_scene_node->get_node_type() != VFXSceneNode::NODE_MESH ||
        active_scene_node->get_mesh().is_null())
        return false;

    const Ref<VFXSceneNode> active = active_scene_node;
    const VFXSceneNode* common_parent = active->get_parent_node();
    const Transform3D active_inverse = active->get_global_transform().affine_inverse();
    Ref<VFXMesh> active_mesh = active->get_mesh();
    Ref<Material> active_material = active_mesh->get_material();
    Ref<Material> joined_material = active_material;
    Ref<VFXMesh> combined = active_mesh->duplicate_mesh();
    if (combined.is_null()) return false;

    std::vector<Ref<VFXSceneNode>> sources;
    for (const Ref<VFXSceneNode>& node : selected_scene_nodes) {
        if (node.is_null() || node == active) continue;
        // Joining parent/child selections would silently discard child
        // hierarchy. Keep this operation predictable by requiring siblings
        // and leaf mesh nodes for now.
        if (node->get_node_type() != VFXSceneNode::NODE_MESH || node->get_mesh().is_null() ||
            node->get_parent_node() != common_parent || node->get_child_count() != 0 ||
            node->has_skin() || node->has_skeleton())
            return false;
        Ref<VFXMesh> source_mesh = node->get_mesh();
        Ref<Material> source_material = source_mesh->get_material();
        if (source_material.is_valid()) {
            if (joined_material.is_valid() && source_material != joined_material)
                return false;
            joined_material = source_material;
        }
        if (node->has_animator()) return false;
        sources.push_back(node);
    }
    if (sources.empty() || active->has_skin() || active->has_skeleton() || active->has_animator())
        return false;

    // Keep the active object's material when present. If it has no material,
    // adopt the first source material; subsequent incompatible materials are
    // rejected above rather than being silently lost.
    if (joined_material.is_valid()) combined->set_material(joined_material);

    for (const Ref<VFXSceneNode>& node : sources) {
        Ref<VFXMesh> source_mesh = node->get_mesh();
        const Transform3D source_to_active = active_inverse * node->get_global_transform();
        const Basis normal_basis = source_to_active.basis.inverse().transposed();

        // Ensure destination UV layers exist before copying face-corner data.
        while (combined->get_uv_layer_count() < source_mesh->get_uv_layer_count())
            combined->add_uv_layer();

        std::vector<int> vertex_map(source_mesh->get_vertex_count(), -1);
        const auto& source_vertices = source_mesh->get_vertices();
        for (int vi = 0; vi < (int)source_vertices.size(); ++vi) {
            const vfx::HEVertex* vertex = source_vertices[vi];
            if (!vertex || vertex->deleted) continue;
            const int new_id = combined->add_vertex(
                source_to_active.xform(vertex->position), vertex->uv, vertex->color);
            vertex_map[vi] = new_id;
            Vector3 transformed_normal = normal_basis.xform(vertex->normal);
            if (transformed_normal.length_squared() > 1e-12f)
                combined->set_vertex_normal(new_id, transformed_normal.normalized());
        }

        const auto& source_faces = source_mesh->get_faces();
        for (int fi = 0; fi < (int)source_faces.size(); ++fi) {
            const vfx::HEFace* face = source_faces[fi];
            if (!face || face->deleted) continue;
            std::vector<vfx::HEVertex*> face_vertices;
            source_mesh->get_face_vertices(fi, face_vertices);
            if (face_vertices.size() < 3) continue;

            std::vector<int> polygon;
            polygon.reserve(face_vertices.size());
            bool valid = true;
            for (vfx::HEVertex* vertex : face_vertices) {
                if (!vertex || vertex->id >= vertex_map.size() || vertex_map[vertex->id] < 0) {
                    valid = false;
                    break;
                }
                polygon.push_back(vertex_map[vertex->id]);
            }
            if (!valid) continue;

            // The current editable mesh builder exposes triangle/quad face
            // constructors. Preserve quads; triangulate larger polygons as a
            // fan while retaining their corner UVs on each generated face.
            const int uv_layer_count = source_mesh->get_uv_layer_count();
            std::vector<PackedVector2Array> source_uvs_by_layer(uv_layer_count);
            for (int layer = 0; layer < uv_layer_count; ++layer)
                source_uvs_by_layer[layer] = source_mesh->get_face_uvs(layer, fi);

            auto append_face_uvs = [&](int destination_face, const std::vector<int>& corners) {
                for (int layer = 0; layer < uv_layer_count; ++layer) {
                    PackedVector2Array uvs;
                    const PackedVector2Array& src_uvs = source_uvs_by_layer[layer];
                    for (int corner : corners) {
                        if (corner >= 0 && corner < src_uvs.size()) uvs.append(src_uvs[corner]);
                    }
                    if (uvs.size() == (int)corners.size())
                        combined->set_face_uvs(layer, destination_face, uvs);
                }
            };

            if (polygon.size() == 3) {
                const int new_face = combined->get_face_count();
                combined->add_triangle(polygon[0], polygon[1], polygon[2]);
                append_face_uvs(new_face, {0, 1, 2});
            } else if (polygon.size() == 4) {
                const int new_face = combined->get_face_count();
                combined->add_quad(polygon[0], polygon[1], polygon[2], polygon[3]);
                append_face_uvs(new_face, {0, 1, 2, 3});
            } else {
                for (size_t corner = 1; corner + 1 < polygon.size(); ++corner) {
                    const int new_face = combined->get_face_count();
                    combined->add_triangle(polygon[0], polygon[corner], polygon[corner + 1]);
                    append_face_uvs(new_face, {0, (int)corner, (int)corner + 1});
                }
            }
        }
    }

    combined->link_twins();
    combined->recalculate_normals();
    combined->recalculate_bounds();
    active->set_mesh(combined);
    set_vfx_mesh(combined);

    // Remove only after geometry has been copied successfully. The active
    // node remains in the scene and retains its original object transform.
    for (const Ref<VFXSceneNode>& node : sources)
        scene->delete_node(node);

    set_active_scene_node(active);
    _update_scene_visual_transforms();
    mark_scene_dirty();
    return true;
}

// Blender-style Merge Selected. The selected component type determines which
// vertices participate: vertex IDs directly, edge endpoints, or all vertices
// belonging to selected faces. The mesh is always edited in its local space.
void VFXEditorNode::merge_selected_vertices(bool at_active) {
    merge_selected_geometry(at_active ? MERGE_AT_ACTIVE : MERGE_AT_CENTER);
}

void VFXEditorNode::merge_selected_geometry(int merge_mode, float distance,
                                             const Vector3& cursor_position) {
    if (mesh.is_null() || edit_mode == MODE_OBJECT) return;

    std::vector<int> ids;
    auto add_id = [&ids](int id) {
        if (id >= 0 && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    };

    if (edit_mode == MODE_VERTEX) {
        for (int id : selected_vertices) add_id(id);
        if (selected_vertex >= 0) add_id(selected_vertex);
    } else if (edit_mode == MODE_EDGE) {
        for (int edge_id : selected_edges) {
            if (edge_id < 0 || edge_id >= mesh->get_edge_count()) continue;
            if (mesh->get_edges()[edge_id]->deleted) continue;
            int a = -1, b = -1;
            mesh->get_edge_endpoints(edge_id, a, b);
            add_id(a);
            add_id(b);
        }
        if (selected_edge >= 0 && selected_edge < mesh->get_edge_count() &&
            !mesh->get_edges()[selected_edge]->deleted) {
            int a = -1, b = -1;
            mesh->get_edge_endpoints(selected_edge, a, b);
            add_id(a);
            add_id(b);
        }
    } else if (edit_mode == MODE_FACE) {
        std::vector<int> face_ids(selected_faces.begin(), selected_faces.end());
        if (selected_face >= 0 && std::find(face_ids.begin(), face_ids.end(), selected_face) == face_ids.end())
            face_ids.push_back(selected_face);
        for (int face_id : face_ids) {
            if (face_id < 0 || face_id >= mesh->get_face_count()) continue;
            if (mesh->get_faces()[face_id]->deleted) continue;
            std::vector<vfx::HEVertex*> face_vertices;
            mesh->get_face_vertices(face_id, face_vertices);
            for (vfx::HEVertex* vertex : face_vertices) if (vertex && !vertex->deleted)
                add_id((int)vertex->id);
        }
    }

    ids.erase(std::remove_if(ids.begin(), ids.end(), [this](int id) {
        return id < 0 || id >= mesh->get_vertex_count() || mesh->get_vertices()[id]->deleted;
    }), ids.end());
    if (ids.size() < 2) return;
    std::sort(ids.begin(), ids.end());

    // Resolve the active component to a vertex in the selected merge set.
    // Vertex mode uses the active vertex; Edge mode uses the first endpoint
    // of the active edge; Face mode uses the first corner of the active face.
    int preferred_active = -1;
    if (edit_mode == MODE_VERTEX && selected_vertex >= 0 &&
        std::find(ids.begin(), ids.end(), selected_vertex) != ids.end()) {
        preferred_active = selected_vertex;
    } else if (edit_mode == MODE_EDGE && selected_edge >= 0 &&
               selected_edge < mesh->get_edge_count() && mesh->get_edges()[selected_edge] &&
               !mesh->get_edges()[selected_edge]->deleted) {
        int endpoint_a = -1, endpoint_b = -1;
        mesh->get_edge_endpoints(selected_edge, endpoint_a, endpoint_b);
        if (std::find(ids.begin(), ids.end(), endpoint_a) != ids.end()) preferred_active = endpoint_a;
        else if (std::find(ids.begin(), ids.end(), endpoint_b) != ids.end()) preferred_active = endpoint_b;
    } else if (edit_mode == MODE_FACE && selected_face >= 0 &&
               selected_face < mesh->get_face_count() && mesh->get_faces()[selected_face] &&
               !mesh->get_faces()[selected_face]->deleted) {
        std::vector<vfx::HEVertex*> active_face_vertices;
        mesh->get_face_vertices(selected_face, active_face_vertices);
        for (vfx::HEVertex* vertex : active_face_vertices) {
            if (vertex && !vertex->deleted &&
                std::find(ids.begin(), ids.end(), (int)vertex->id) != ids.end()) {
                preferred_active = (int)vertex->id;
                break;
            }
        }
    }
    if (preferred_active < 0) preferred_active = ids.front();

    // By Distance welds only vertices within the requested threshold. It does
    // not collapse the entire selection into one point.
    if (merge_mode == MERGE_BY_DISTANCE) {
        if (distance <= 0.0f) return;
        std::vector<int> parent(ids.size());
        for (size_t i = 0; i < parent.size(); ++i) parent[i] = (int)i;
        auto find_root = [&parent](int x) {
            int r = x;
            while (parent[r] != r) r = parent[r];
            while (parent[x] != x) { int n = parent[x]; parent[x] = r; x = n; }
            return r;
        };
        for (size_t i = 0; i < ids.size(); ++i) {
            const Vector3 pi = mesh->get_vertex_position(ids[i]);
            for (size_t j = i + 1; j < ids.size(); ++j) {
                if (pi.distance_to(mesh->get_vertex_position(ids[j])) <= distance) {
                    int ri = find_root((int)i), rj = find_root((int)j);
                    if (ri != rj) parent[rj] = ri;
                }
            }
        }
        std::vector<std::vector<int>> groups(ids.size());
        for (size_t i = 0; i < ids.size(); ++i) groups[find_root((int)i)].push_back(ids[i]);
        bool changed = false;
        int survivor = -1;
        for (const auto& group : groups) {
            if (group.size() < 2) continue;
            int keep = group.front();
            Vector3 average;
            for (int id : group) average += mesh->get_vertex_position(id);
            average /= (float)group.size();
            for (size_t i = 1; i < group.size(); ++i)
                mesh->merge_vertices(keep, group[i]);
            mesh->set_vertex_position(keep, average);
            if (survivor < 0) survivor = keep;
            changed = true;
        }
        if (!changed) return;
        clear_selection();
        if (survivor >= 0) { selected_vertices.insert(survivor); selected_vertex = survivor; }
    } else {
        const int keep = (merge_mode == MERGE_AT_ACTIVE) ? preferred_active : ids.front();
        Vector3 target;
        if (merge_mode == MERGE_AT_CURSOR) {
            target = cursor_position;
        } else if (merge_mode == MERGE_AT_ACTIVE) {
            target = mesh->get_vertex_position(keep);
        } else {
            for (int id : ids) target += mesh->get_vertex_position(id);
            target /= (float)ids.size();
        }
        for (int id : ids) {
            if (id != keep && !mesh->get_vertices()[id]->deleted)
                mesh->merge_vertices(keep, id);
        }
        mesh->set_vertex_position(keep, target);
        clear_selection();
        selected_vertices.insert(keep);
        selected_vertex = keep;
    }

    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::dissolve_selected_edges() {
    if (mesh.is_null() || edit_mode != MODE_EDGE || selected_edges.empty()) return;
    std::vector<int> ids(selected_edges.begin(), selected_edges.end());
    std::sort(ids.begin(), ids.end(), std::greater<int>());
    for (int id : ids) {
        if (id >= 0 && id < mesh->get_edge_count() && !mesh->get_edges()[id]->deleted)
            mesh->dissolve_edge(id);
    }
    clear_selection();
    if (auto_update) _update_godot_mesh();
    _build_selection_mesh();
    _update_gizmo_for_selection();
}

void VFXEditorNode::select_edge_loop() {
    if (mesh.is_null() || edit_mode != MODE_EDGE || selected_edges.empty()) return;
    int seed = *selected_edges.begin();
    PackedInt32Array loop = mesh->get_edge_loop(seed);
    if (loop.is_empty()) return;
    selected_edges.clear();
    for (int i = 0; i < loop.size(); ++i) {
        int id = loop[i];
        if (id >= 0 && id < mesh->get_edge_count() && !mesh->get_edges()[id]->deleted)
            selected_edges.insert(id);
    }
    _build_selection_mesh();
}

void VFXEditorNode::select_edge_ring() {
    if (mesh.is_null() || edit_mode != MODE_EDGE || selected_edges.empty()) return;
    int seed = *selected_edges.begin();
    PackedInt32Array ring = mesh->get_edge_ring(seed);
    if (ring.is_empty()) return;
    selected_edges.clear();
    for (int i = 0; i < ring.size(); ++i) {
        int id = ring[i];
        if (id >= 0 && id < mesh->get_edge_count() && !mesh->get_edges()[id]->deleted)
            selected_edges.insert(id);
    }
    _build_selection_mesh();
}

// ============================================================================
// CURVE
// ============================================================================
void VFXEditorNode::create_curve_tube(const PackedVector3Array& points, float radius, int segments, int rings) {
    Ref<VFXCurve> curve;
    curve.instantiate();
    for (int i = 0; i < points.size(); i++) {
        curve->add_point(points[i]);
    }
    Ref<VFXMesh> m = curve->to_tube_mesh(radius, segments, rings);
    set_vfx_mesh(m);
}

void VFXEditorNode::create_curve_ribbon(const PackedVector3Array& points, float width, int segments) {
    Ref<VFXCurve> curve;
    curve.instantiate();
    for (int i = 0; i < points.size(); i++) {
        curve->add_point(points[i]);
    }
    Ref<VFXMesh> m = curve->to_ribbon_mesh(width, segments);
    set_vfx_mesh(m);
}

void VFXEditorNode::set_active_curve(const Ref<VFXCurve>& curve) {
    active_curve = curve;
}

Ref<VFXCurve> VFXEditorNode::get_active_curve() const {
    return active_curve;
}

void VFXEditorNode::curve_to_mesh(float radius, int segments, int rings) {
    if (active_curve.is_null()) return;
    Ref<VFXMesh> m = active_curve->to_tube_mesh(radius, segments, rings);
    set_vfx_mesh(m);
}

// ============================================================================
// TEXTURE PAINTER
// ============================================================================
void VFXEditorNode::set_texture_painter(const Ref<VFXTexturePainter>& p_painter) {
    painter = p_painter;
    if (painter.is_valid() && mesh.is_valid()) {
        painter->set_mesh(mesh);
    }
}

Ref<VFXTexturePainter> VFXEditorNode::get_texture_painter() const {
    return painter;
}

void VFXEditorNode::paint_at(const Vector3& ray_origin, const Vector3& ray_dir) {
    if (painter.is_valid()) {
        painter->paint_at(ray_origin, ray_dir);
    }
}
