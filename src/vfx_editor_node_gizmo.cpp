#include "vfx_editor_node.h"
#include "vfx_editor_utils.h"
#include "vfx_math.h"
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <cmath>
#include <cstdlib>

using namespace godot;


// Returns the signed coordinate of the closest point between a camera ray and
// an infinite gizmo axis. Unlike a ray/plane intersection this remains stable
// for most camera angles and does not depend on an arbitrarily chosen plane.
static bool gizmo_ray_axis_parameter(const Vector3 &ray_origin, const Vector3 &ray_direction,
        const Vector3 &axis_origin, const Vector3 &axis_direction, float &out_parameter) {
    Vector3 d = ray_direction.normalized();
    Vector3 a = axis_direction.normalized();
    if (d.length_squared() < 0.000001f || a.length_squared() < 0.000001f) return false;
    Vector3 w = ray_origin - axis_origin;
    float da = d.dot(a);
    float denominator = 1.0f - da * da;
    // At near-parallel angles the axis projects to almost a point on screen;
    // there is no reliable unique closest-point solution.
    if (denominator < 0.0004f) return false;
    out_parameter = (a.dot(w) - da * d.dot(w)) / denominator;
    return std::isfinite(out_parameter);
}

static Vector3 gizmo_drag_axis_vector(const Transform3D &transform, int axis, bool global_object) {
    if (global_object) {
        if (axis == VFXEditorNode::GIZMO_X) return Vector3(1, 0, 0);
        if (axis == VFXEditorNode::GIZMO_Y) return Vector3(0, 1, 0);
        return Vector3(0, 0, 1);
    }
    return transform.basis.get_column(axis).normalized();
}

// ============================================================================
// INLINE HELPERS — cone for arrowheads
// ============================================================================
static void append_cone(PackedVector3Array& verts, PackedColorArray& cols, PackedInt32Array& idx,
    const Vector3& tip, const Vector3& dir, float height, float radius, int segs, const Color& col) {
    Vector3 base_center = tip - dir.normalized() * height;
    Vector3 up = fabs(dir.dot(Vector3(0, 1, 0))) < 0.99f ? Vector3(0, 1, 0) : Vector3(1, 0, 0);
    Vector3 right = dir.cross(up).normalized();
    up = right.cross(dir).normalized();

    int tip_idx = verts.size();
    verts.push_back(tip); cols.push_back(col);

    int base_start = verts.size();
    for (int i = 0; i < segs; i++) {
        float ang = (float)i / (float)segs * 3.14159265f * 2.0f;
        Vector3 p = base_center + right * cosf(ang) * radius + up * sinf(ang) * radius;
        verts.push_back(p); cols.push_back(col);
    }

    for (int i = 0; i < segs; i++) {
        int a = base_start + i;
        int b = base_start + (i + 1) % segs;
        idx.push_back(tip_idx); idx.push_back(b); idx.push_back(a);
    }
}

// ============================================================================
// GIZMO — RAYCAST (3D)
// ============================================================================
int VFXEditorNode::raycast_gizmo(const Vector3& ray_origin, const Vector3& ray_dir) {
    if (!gizmo_node || !gizmo_node->is_visible()) return GIZMO_NONE;

    Transform3D inv = _get_visual_gizmo_transform().affine_inverse();
    Vector3 ro = inv.xform(ray_origin);
    Vector3 rd = inv.basis.xform(ray_dir).normalized();

    float s = gizmo_screen_scale;
    float best_t = 1e20f;
    int best = GIZMO_NONE;

    if (gizmo_mode == GIZMO_TRANSLATE) {
        auto test_axis = [&](int axis, const Vector3& dir) {
            float t;
            if (vfx_editor::ray_vs_segment(ro, rd, Vector3(), dir * s, s * 0.12f, t)) {
                if (t < best_t) { best_t = t; best = axis; }
            }
        };

        test_axis(GIZMO_X, Vector3(1, 0, 0));
        test_axis(GIZMO_Y, Vector3(0, 1, 0));
        test_axis(GIZMO_Z, Vector3(0, 0, 1));

        auto test_plane_axis = [&](int axis, const Plane& pl, float c1min, float c1max, float c2min, float c2max, int c1_axis, int c2_axis) {
            Vector3 hit;
            if (!vfx_editor::ray_vs_plane(ro, rd, pl, hit)) return;
            float c1 = (c1_axis == 0) ? hit.x : (c1_axis == 1) ? hit.y : hit.z;
            float c2 = (c2_axis == 0) ? hit.x : (c2_axis == 1) ? hit.y : hit.z;
            if (c1 >= c1min && c1 <= c1max && c2 >= c2min && c2 <= c2max) {
                float t = (hit - ro).dot(rd);
                if (t >= 0.0f && t < best_t) { best_t = t; best = axis; }
            }
        };

        float p1 = s * 0.08f;
        float p2 = s * 0.28f;
        test_plane_axis(GIZMO_XY, Plane(Vector3(0, 0, 1), 0), p1, p2, p1, p2, 0, 1);
        test_plane_axis(GIZMO_XZ, Plane(Vector3(0, 1, 0), 0), p1, p2, p1, p2, 0, 2);
        test_plane_axis(GIZMO_YZ, Plane(Vector3(1, 0, 0), 0), p1, p2, p1, p2, 1, 2);
    }
    else if (gizmo_mode == GIZMO_ROTATE) {
        float ring_r = s * 0.85f;

        // === TIER 1: Sphere intersection (rotation ball) ===
        Vector3 hit_pos, hit_normal;
        float ray_len = s * ring_r * 4.0f;
        if (vfx_editor::ray_vs_sphere(ro, rd, Vector3(), s * ring_r, hit_pos, hit_normal)) {
            Vector3 local_hit = hit_pos.abs();
            int min_axis = (local_hit.x < local_hit.y) ? ((local_hit.x < local_hit.z) ? 0 : 2) : ((local_hit.y < local_hit.z) ? 1 : 2);
            if (local_hit[min_axis] < s * 0.06f) {
                best = min_axis;
            }
        }

        // === TIER 2: Ray vs ring plane (face-on rings) ===
        if (best == GIZMO_NONE) {
            for (int i = 0; i < 3; i++) {
                Vector3 normal = (i == 0) ? Vector3(1,0,0) : (i == 1) ? Vector3(0,1,0) : Vector3(0,0,1);
                Plane pl(normal, 0.0f);
                Vector3 hit;
                if (!vfx_editor::ray_vs_plane(ro, rd, pl, hit)) continue;
                float dist = hit.length();
                float tol = s * 0.08f;
                if (fabs(dist - ring_r) < tol) {
                    float t = (hit - ro).dot(rd);
                    if (t >= 0.0f && t < best_t) { best_t = t; best = i; }
                }
            }
        }

        // === TIER 3: View rotation ring (outer circle) ===
        if (best == GIZMO_NONE) {
            Vector3 cam_dir = inv.basis.xform(camera->get_global_transform().basis.get_column(2)).normalized();
            Plane view_pl(cam_dir, 0.0f);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ro, rd, view_pl, hit)) {
                float dist = hit.length();
                float view_r = s * 1.05f;
                float tol = s * 0.06f;
                if (fabs(dist - view_r) < tol) {
                    float t = (hit - ro).dot(rd);
                    if (t >= 0.0f && t < best_t) { best_t = t; best = GIZMO_VIEW_ROTATE; }
                }
            }
        }

        // === TIER 4: Trackball (inner sphere) ===
        if (best == GIZMO_NONE) {
            Vector3 hit;
            if (vfx_editor::ray_vs_sphere(ro, rd, Vector3(), s * (ring_r - 0.08f), hit, hit_normal)) {
                float t = (hit - ro).dot(rd);
                if (t >= 0.0f && t < best_t) { best_t = t; best = GIZMO_TRACKBALL; }
            }
        }
    }
    else if (gizmo_mode == GIZMO_SCALE) {
        auto test_axis = [&](int axis, const Vector3& dir) {
            float t;
            if (vfx_editor::ray_vs_segment(ro, rd, Vector3(), dir * s, s * 0.12f, t)) {
                if (t < best_t) { best_t = t; best = axis; }
            }
        };
        test_axis(GIZMO_X, Vector3(1, 0, 0));
        test_axis(GIZMO_Y, Vector3(0, 1, 0));
        test_axis(GIZMO_Z, Vector3(0, 0, 1));

        float box = s * 0.08f;
        float h = box * 0.5f;
        auto test_box = [&](int axis, const Vector3& center) {
            for (int f = 0; f < 6; f++) {
                Vector3 n;
                switch (f) {
                    case 0: n = Vector3( 1, 0, 0); break;
                    case 1: n = Vector3(-1, 0, 0); break;
                    case 2: n = Vector3(0, 1, 0); break;
                    case 3: n = Vector3(0, -1, 0); break;
                    case 4: n = Vector3(0, 0, 1); break;
                    case 5: n = Vector3(0, 0, -1); break;
                }
                Plane pl(n, -n.dot(center));
                Vector3 hit;
                if (!vfx_editor::ray_vs_plane(ro, rd, pl, hit)) continue;
                Vector3 local = hit - center;
                if (fabs(local.x) <= h && fabs(local.y) <= h && fabs(local.z) <= h) {
                    float t = (hit - ro).dot(rd);
                    if (t >= 0.0f && t < best_t) { best_t = t; best = axis; }
                }
            }
        };
        test_box(GIZMO_XYZ, Vector3());
    }

    if (best != gizmo_hover_axis) {
        gizmo_hover_axis = best;
        _build_gizmo_mesh();
    }
    return best;
}

// ============================================================================
// GIZMO — SCREEN-SPACE RAYCAST
// ============================================================================
// ============================================================================
// GIZMO — PURE SCREEN-SPACE QUERY (no side effects)
// ============================================================================
int VFXEditorNode::_query_gizmo_screen_hit(const Vector2& screen_pos, float& out_best_dist_sq) const {
    out_best_dist_sq = 1e20f;
    if (!gizmo_node || !gizmo_node->is_visible() || !camera) return GIZMO_NONE;

    Transform3D visual = _get_visual_gizmo_transform();
    float s = gizmo_screen_scale;
    float best_score = gizmo_select_pixel_tolerance * gizmo_select_pixel_tolerance;
    int best = GIZMO_NONE;

    auto to_screen = [&](const Vector3& wp) -> Vector2 {
        return camera->unproject_position(wp);
    };

    Vector3 o = visual.get_origin();
    Vector2 o_screen = to_screen(o);

    Vector3 o_local = camera->get_global_transform().affine_inverse().xform(o);
    if (o_local.z >= 0.0f) return GIZMO_NONE;

    if (gizmo_mode == GIZMO_TRANSLATE) {
        for (int i = 0; i < 3; i++) {
            Vector3 tip = o + visual.basis.get_column(i).normalized() * s;
            Vector2 tip_screen = to_screen(tip);
            float d2 = _point_segment_dist_sq_2d(screen_pos, o_screen, tip_screen);
            if (d2 < best_score) {
                best_score = d2;
                best = i;
            }
        }

        float p1 = s * 0.18f;
        float p2 = s * 0.38f;

        auto test_plane = [&](int axis, const Vector3& local_a, const Vector3& local_b, const Vector3& local_c) {
            Vector2 sa = to_screen(o + visual.basis.xform(local_a));
            Vector2 sb = to_screen(o + visual.basis.xform(local_b));
            Vector2 sc = to_screen(o + visual.basis.xform(local_c));

            PackedVector2Array tri;
            tri.push_back(sa); tri.push_back(sb); tri.push_back(sc);

            if (_point_in_polygon_2d(screen_pos, tri)) {
                Vector2 center = (sa + sb + sc) / 3.0f;
                float d2 = screen_pos.distance_squared_to(center);
                if (d2 < best_score) {
                    best_score = d2;
                    best = axis;
                }
            }
        };

        test_plane(GIZMO_XY, Vector3(p1, p2, 0), Vector3(p2, p1, 0), Vector3(p1, p1, 0));
        test_plane(GIZMO_XZ, Vector3(p1, 0, p2), Vector3(p2, 0, p1), Vector3(p1, 0, p1));
        test_plane(GIZMO_YZ, Vector3(0, p1, p2), Vector3(0, p2, p1), Vector3(0, p1, p1));
    }
    else if (gizmo_mode == GIZMO_ROTATE) {
        float ring_r = s * 0.85f;
        int segs = 32;
        Transform3D cam_inv = camera->get_global_transform().affine_inverse();

        for (int i = 0; i < 3; i++) {
            Vector3 u = visual.basis.get_column((i + 1) % 3).normalized();
            Vector3 v = visual.basis.get_column((i + 2) % 3).normalized();

            float closest_d2 = 1e20f;
            int visible_segs = 0;

            for (int j = 0; j < segs; j++) {
                float ang0 = (float)j / segs * 3.14159265f * 2.0f;
                float ang1 = (float)((j + 1) % segs) / segs * 3.14159265f * 2.0f;

                Vector3 p0 = o + (u * cosf(ang0) + v * sinf(ang0)) * ring_r;
                Vector3 p1 = o + (u * cosf(ang1) + v * sinf(ang1)) * ring_r;

                Vector3 l0 = cam_inv.xform(p0);
                Vector3 l1 = cam_inv.xform(p1);
                if (l0.z >= 0.0f || l1.z >= 0.0f) continue;

                visible_segs++;
                Vector2 s0 = camera->unproject_position(p0);
                Vector2 s1 = camera->unproject_position(p1);
                float d2 = _point_segment_dist_sq_2d(screen_pos, s0, s1);
                if (d2 < closest_d2) closest_d2 = d2;
            }

            if (visible_segs < 4) {
                Vector2 center_screen = camera->unproject_position(o);
                float dist_from_center = screen_pos.distance_to(center_screen);
                float expected_radius = (camera->unproject_position(o + u * ring_r) - center_screen).length();
                float d2 = (dist_from_center - expected_radius) * (dist_from_center - expected_radius);
                if (d2 < closest_d2) closest_d2 = d2;
            }

            if (closest_d2 < best_score) {
                best_score = closest_d2;
                best = i;
            }
        }

        if (best == GIZMO_NONE) {
            Vector2 center_screen = camera->unproject_position(o);
            float view_r = (camera->unproject_position(o + visual.basis.get_column(0) * s * 1.05f) - center_screen).length();
            float d2 = (screen_pos.distance_to(center_screen) - view_r) * (screen_pos.distance_to(center_screen) - view_r);
            if (d2 < best_score) {
                best_score = d2;
                best = GIZMO_VIEW_ROTATE;
            }
        }

        if (best == GIZMO_NONE) {
            float track_r_screen = (camera->unproject_position(o + visual.basis.get_column(0) * s * 0.08f) - o_screen).length();
            float trackball_tol_sq = MAX(track_r_screen * track_r_screen, 36.0f);
            float d2 = screen_pos.distance_squared_to(o_screen);
            if (d2 < trackball_tol_sq) {
                best = GIZMO_TRACKBALL;
                best_score = d2;
            }
        }
    }
    else if (gizmo_mode == GIZMO_SCALE) {
        for (int i = 0; i < 3; i++) {
            Vector3 tip = o + visual.basis.get_column(i).normalized() * s;
            Vector2 tip_screen = to_screen(tip);
            float d2 = _point_segment_dist_sq_2d(screen_pos, o_screen, tip_screen);
            if (d2 < best_score) {
                best_score = d2;
                best = i;
            }
        }

        float d2 = screen_pos.distance_squared_to(o_screen);
        float box_r_screen = (camera->unproject_position(o + visual.basis.get_column(0) * s * 0.056f) - o_screen).length();
        float box_tol_sq = MAX(box_r_screen * box_r_screen, 36.0f);
        if (d2 < box_tol_sq && d2 < best_score) {
            best_score = d2;
            best = GIZMO_XYZ;
        }
    }

    out_best_dist_sq = best_score;
    return best;
}

// ============================================================================
// GIZMO — SCREEN-SPACE RAYCAST (with hover/build side effects)
// ============================================================================
void VFXEditorNode::_clear_gizmo_hover() {
    if (gizmo_hover_axis == GIZMO_NONE) return;
    gizmo_hover_axis = GIZMO_NONE;
    _build_gizmo_mesh();
}

int VFXEditorNode::screen_raycast_gizmo(const Vector2& screen_pos) {
    float dist_sq = 0.0f;
    int best = _query_gizmo_screen_hit(screen_pos, dist_sq);
    if (best != gizmo_hover_axis) {
        gizmo_hover_axis = best;
        _build_gizmo_mesh();
    }
    return best;
}

// ============================================================================
// GIZMO — SCREEN-SPACE DISTANCE TO A SPECIFIC AXIS
// ============================================================================
float VFXEditorNode::_gizmo_screen_distance(const Vector2& screen_pos, int axis) const {
    if (axis == GIZMO_NONE) return 1e10f;
    float dist_sq = 0.0f;
    int hit = _query_gizmo_screen_hit(screen_pos, dist_sq);
    if (hit == axis) return Math::sqrt(dist_sq);
    return 1e10f;
}

// ============================================================================
// GIZMO — DRAG BEGIN
// ============================================================================
void VFXEditorNode::gizmo_begin_drag(int axis, const Vector3& ray_origin, const Vector3& ray_dir) {
    gizmo_undo_before = _capture_gizmo_undo_state();
    UtilityFunctions::print("[UNDO-DIAG] C++ gizmo_begin_drag axis=", axis, " snapshot_kind=", gizmo_undo_before.get("kind", String("empty")), " snapshot_empty=", gizmo_undo_before.is_empty());
    gizmo_drag_changed = false;
    gizmo_drag_axis = axis;
    gizmo_drag_start_transform = gizmo_transform;
    gizmo_is_trackball = false;
    gizmo_rotation_angle = 0.0f;
    gizmo_drag_initial_vector = Vector3();
    gizmo_trackball_previous_vector = Vector3();
    gizmo_trackball_accumulated_rotation = Quaternion(0, 0, 0, 1);
    gizmo_drag_axis_parameter_valid = false;

    // Multi-select object drag: remember every selected node's world transform
    // so gizmo_drag() can reapply one shared delta to all of them.
    object_drag_start_transforms.clear();
    object_drag_active_start = Transform3D();
    if (edit_mode == MODE_OBJECT && active_scene_node.is_valid()
            && selected_scene_nodes.size() > 1) {
        object_drag_active_start = active_scene_node->get_global_transform();
        object_drag_start_transforms.resize(selected_scene_nodes.size());
        for (size_t i = 0; i < selected_scene_nodes.size(); i++) {
            object_drag_start_transforms[i] = selected_scene_nodes[i].is_valid()
                ? selected_scene_nodes[i]->get_global_transform()
                : Transform3D();
        }
    }

    mesh_edit_verts.clear();
    mesh_edit_initial_positions.clear();
    mesh_edit_weights.clear();

    // Capture the selected bone's local pose at drag start. The drag update
    // applies deltas ABSOLUTELY (start pose + total delta); without this the
    // full delta is re-added onto the current pose on every motion event and
    // the bone flies ~N x too far (N = number of motion events).
    gizmo_drag_start_bone_local = Transform3D();
    gizmo_drag_start_bone_parent_local = Transform3D();
    if (edit_mode == MODE_OBJECT && selected_bone >= 0 && skeleton.is_valid()) {
        skeleton->update_transforms();
        Basis rot_basis(skeleton->get_bone_local_rotation(selected_bone));
        rot_basis = rot_basis.scaled(skeleton->get_bone_local_scale(selected_bone));
        gizmo_drag_start_bone_local.set_basis(rot_basis);
        gizmo_drag_start_bone_local.set_origin(skeleton->get_bone_local_position(selected_bone));

        // In Rigging mode a connected bone's head is its parent's endpoint.
        // Save that parent pose too, so dragging moves the shared joint and
        // therefore the selected bone plus its complete descendant chain.
        int bone_parent = skeleton->get_bone_parent(selected_bone);
        if (rigging_mode && bone_parent >= 0) {
            Basis parent_basis(skeleton->get_bone_local_rotation(bone_parent));
            parent_basis = parent_basis.scaled(skeleton->get_bone_local_scale(bone_parent));
            gizmo_drag_start_bone_parent_local.set_basis(parent_basis);
            gizmo_drag_start_bone_parent_local.set_origin(skeleton->get_bone_local_position(bone_parent));
        }
    }

    if (edit_mode != MODE_OBJECT && mesh.is_valid()) {
        std::unordered_set<int> unique_verts;
        Vector3 center = gizmo_transform.get_origin();

        if (edit_mode == MODE_VERTEX) {
            for (int v : selected_vertices) {
                if (v >= 0 && v < mesh->get_vertex_count() && !mesh->get_vertices()[v]->deleted && unique_verts.insert(v).second) {
                    mesh_edit_verts.push_back(v);
                    mesh_edit_initial_positions.push_back(mesh->get_vertex_position(v));
                    mesh_edit_weights.push_back(1.0f);
                }
            }
        } else if (edit_mode == MODE_EDGE) {
            for (int e : selected_edges) {
                int v0, v1;
                mesh->get_edge_endpoints(e, v0, v1);
                if (v0 >= 0 && !mesh->get_vertices()[v0]->deleted && unique_verts.insert(v0).second) {
                    mesh_edit_verts.push_back(v0);
                    mesh_edit_initial_positions.push_back(mesh->get_vertex_position(v0));
                    mesh_edit_weights.push_back(1.0f);
                }
                if (v1 >= 0 && !mesh->get_vertices()[v1]->deleted && unique_verts.insert(v1).second) {
                    mesh_edit_verts.push_back(v1);
                    mesh_edit_initial_positions.push_back(mesh->get_vertex_position(v1));
                    mesh_edit_weights.push_back(1.0f);
                }
            }
        } else if (edit_mode == MODE_FACE) {
            for (int f : selected_faces) {
                std::vector<vfx::HEVertex*> fverts;
                mesh->get_face_vertices(f, fverts);
                for (auto* v : fverts) {
                    if (!v->deleted && unique_verts.insert((int)v->id).second) {
                        mesh_edit_verts.push_back((int)v->id);
                        mesh_edit_initial_positions.push_back(v->position);
                        mesh_edit_weights.push_back(1.0f);
                    }
                }
            }
        }

        if (proportional_editing && proportional_radius > 0.001f) {
            for (auto* v : mesh->get_vertices()) {
                if (v->deleted || unique_verts.find((int)v->id) != unique_verts.end()) continue;
                float dist = (v->position - center).length();
                if (dist < proportional_radius) {
                    float t = dist / proportional_radius;
                    float w = _falloff_weight(t);
                    if (w > 0.001f) {
                        mesh_edit_verts.push_back((int)v->id);
                        mesh_edit_initial_positions.push_back(v->position);
                        mesh_edit_weights.push_back(w);
                    }
                }
            }
        }
    }

    Vector3 origin = gizmo_transform.get_origin();

    if (gizmo_mode == GIZMO_TRANSLATE) {
        if (axis <= GIZMO_Z) {
            const bool global_object = (edit_mode == MODE_OBJECT && !gizmo_local);
            gizmo_drag_axis_direction = gizmo_drag_axis_vector(gizmo_drag_start_transform, axis, global_object);
            gizmo_drag_axis_parameter_valid = gizmo_ray_axis_parameter(ray_origin, ray_dir, origin,
                    gizmo_drag_axis_direction, gizmo_drag_axis_start_parameter);
            // Keep a fallback plane for the singular, almost-camera-aligned case.
            Vector3 normal = ray_dir.normalized();
            if (gizmo_drag_axis_parameter_valid) {
                normal = gizmo_drag_axis_direction.cross(ray_dir).cross(gizmo_drag_axis_direction).normalized();
                if (normal.length_squared() < 0.0001f) normal = ray_dir.normalized();
            }
            gizmo_drag_plane = Plane(normal, origin);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ray_origin, ray_dir, gizmo_drag_plane, hit)) gizmo_drag_start_point = hit;
        } else {
            Vector3 normal;
            if (axis == GIZMO_XY) normal = gizmo_transform.basis.xform(Vector3(0, 0, 1)).normalized();
            else if (axis == GIZMO_XZ) normal = gizmo_transform.basis.xform(Vector3(0, 1, 0)).normalized();
            else normal = gizmo_transform.basis.xform(Vector3(1, 0, 0)).normalized();
            gizmo_drag_plane = Plane(normal, origin);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ray_origin, ray_dir, gizmo_drag_plane, hit)) gizmo_drag_start_point = hit;
        }
    }
    else if (gizmo_mode == GIZMO_ROTATE) {
        gizmo_drag_plane = Plane(Vector3(), 0.0f); // unused for rotation, we use screen-space

        Vector3 normal;
        if (axis == GIZMO_X) normal = gizmo_transform.basis.xform(Vector3(1,0,0)).normalized();
        else if (axis == GIZMO_Y) normal = gizmo_transform.basis.xform(Vector3(0,1,0)).normalized();
        else if (axis == GIZMO_Z) normal = gizmo_transform.basis.xform(Vector3(0,0,1)).normalized();
        else if (axis == GIZMO_VIEW_ROTATE) normal = camera->get_global_transform().basis.get_column(2).normalized();
        else normal = Vector3(0, 1, 0);

        // For axis rotation: intersect with the ring plane to get initial vector
        if (axis <= GIZMO_Z || axis == GIZMO_VIEW_ROTATE) {
            Plane ring_plane(normal, origin);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ray_origin, ray_dir, ring_plane, hit)) {
                gizmo_drag_start_point = hit;
                gizmo_drag_initial_vector = (hit - origin).normalized();
                if (gizmo_drag_initial_vector.length_squared() < 0.0001f) {
                    // Fallback: pick a perpendicular vector in world space
                    Vector3 perp = (fabs(normal.dot(Vector3(0,1,0))) < 0.9f) ? Vector3(0,1,0) : Vector3(1,0,0);
                    gizmo_drag_initial_vector = normal.cross(perp).normalized();
                }
            }
        }
        else if (axis == GIZMO_TRACKBALL) {
            // Trackball: use camera-facing plane
            Vector3 cam_normal = camera->get_global_transform().basis.get_column(2).normalized();
            gizmo_drag_plane = Plane(cam_normal, origin);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ray_origin, ray_dir, gizmo_drag_plane, hit)) {
                gizmo_drag_start_point = hit;
                gizmo_drag_initial_vector = (hit - origin).normalized();
                gizmo_trackball_previous_vector = gizmo_drag_initial_vector;
            }
            gizmo_trackball_accumulated_rotation = Quaternion(0, 0, 0, 1);
            gizmo_is_trackball = true;
        }

        gizmo_drag_start_rotation = gizmo_transform.basis.get_rotation_quaternion();
    }
    else if (gizmo_mode == GIZMO_SCALE) {
        gizmo_drag_start_scale = gizmo_transform.basis.get_scale();
        if (axis <= GIZMO_Z) {
            const bool global_object = (edit_mode == MODE_OBJECT && !gizmo_local);
            gizmo_drag_axis_direction = gizmo_drag_axis_vector(gizmo_drag_start_transform, axis, global_object);
            gizmo_drag_axis_parameter_valid = gizmo_ray_axis_parameter(ray_origin, ray_dir, origin,
                    gizmo_drag_axis_direction, gizmo_drag_axis_start_parameter);
            gizmo_drag_start_point = Vector3(fabs(gizmo_drag_axis_start_parameter), 0, 0);
        } else {
            gizmo_drag_plane = Plane(ray_dir.normalized(), origin);
            Vector3 hit;
            if (vfx_editor::ray_vs_plane(ray_origin, ray_dir, gizmo_drag_plane, hit))
                gizmo_drag_start_point = Vector3((hit - origin).length(), 0, 0);
        }
    }
}

// ============================================================================
// GIZMO — DRAG UPDATE
// ============================================================================
void VFXEditorNode::gizmo_drag(const Vector3& ray_origin, const Vector3& ray_dir) {
    if (gizmo_drag_axis == GIZMO_NONE) return;

    Vector3 hit;
    Vector3 origin = gizmo_transform.get_origin();
    bool is_global_object = (edit_mode == MODE_OBJECT && !gizmo_local);

    // Axis drags use the closest ray/axis parameter; plane handles remain for
    // plane handles and uniform scale. Rotation computes its own intersections.
    const bool axis_handle = gizmo_drag_axis <= GIZMO_Z;
    if (gizmo_mode != GIZMO_ROTATE && !(axis_handle && gizmo_drag_axis_parameter_valid)) {
        if (!vfx_editor::ray_vs_plane(ray_origin, ray_dir, gizmo_drag_plane, hit)) return;
    }
    // Shared displacement for plane handles and the axis fallback path.
    // Rotation and closest-ray/axis paths do not consume this value.
    Vector3 delta;
    if (gizmo_mode != GIZMO_ROTATE) delta = hit - gizmo_drag_start_point;

    if (gizmo_mode == GIZMO_TRANSLATE) {
        Transform3D t = gizmo_drag_start_transform;
        if (gizmo_drag_axis <= GIZMO_Z) {
            Vector3 axis = gizmo_drag_axis_direction;
            float current_parameter = 0.0f;
            if (gizmo_drag_axis_parameter_valid) {
                if (!gizmo_ray_axis_parameter(ray_origin, ray_dir, gizmo_drag_start_transform.origin,
                        axis, current_parameter)) return;
                float proj = current_parameter - gizmo_drag_axis_start_parameter;
                t.set_origin(t.get_origin() + axis * proj);
            } else {
                float proj = delta.dot(axis);
                t.set_origin(t.get_origin() + axis * proj);
            }
        } else if (gizmo_drag_axis == GIZMO_XY || gizmo_drag_axis == GIZMO_XZ || gizmo_drag_axis == GIZMO_YZ) {
            t.set_origin(t.get_origin() + delta);
        }
        gizmo_transform = t;
    }
    else if (gizmo_mode == GIZMO_ROTATE) {
        // Use START transform for normal so it doesn't drift during the drag
        Vector3 normal;
        if (gizmo_drag_axis == GIZMO_X)      normal = is_global_object ? Vector3(1,0,0) : gizmo_drag_start_transform.basis.xform(Vector3(1,0,0)).normalized();
        else if (gizmo_drag_axis == GIZMO_Y) normal = is_global_object ? Vector3(0,1,0) : gizmo_drag_start_transform.basis.xform(Vector3(0,1,0)).normalized();
        else if (gizmo_drag_axis == GIZMO_Z) normal = is_global_object ? Vector3(0,0,1) : gizmo_drag_start_transform.basis.xform(Vector3(0,0,1)).normalized();
        else if (gizmo_drag_axis == GIZMO_VIEW_ROTATE) normal = camera->get_global_transform().basis.get_column(2).normalized();
        else normal = Vector3(0, 1, 0);

        if (gizmo_is_trackball || gizmo_drag_axis == GIZMO_TRACKBALL) {
            // === TRACKBALL ROTATION ===
            Vector3 current_vec = (hit - origin).normalized();
            if (current_vec.length_squared() < 0.0001f) return;
            if (gizmo_drag_initial_vector.length_squared() < 0.0001f) return;

            // Accumulate each mouse-step rotation instead of measuring one
            // shortest-arc rotation from the original point to the current
            // point. A single start-to-current acos() is limited to 180
            // degrees, which makes a full trackball loop appear to snap.
            Vector3 previous_vec = gizmo_trackball_previous_vector;
            if (previous_vec.length_squared() < 0.0001f) {
                previous_vec = current_vec;
                gizmo_trackball_previous_vector = current_vec;
                return;
            }

            float dot = vfx::clampf(previous_vec.dot(current_vec), -1.0f, 1.0f);
            Vector3 cross = previous_vec.cross(current_vec);
            float cross_length = cross.length();
            float step_angle = atan2f(cross_length, dot);

            if (step_angle > 0.0001f) {
                Vector3 rot_axis;
                if (cross_length > 0.00001f) {
                    rot_axis = cross / cross_length;
                } else {
                    // Stable axis for the rare nearly-antipodal sample.
                    Vector3 fallback = (fabs(previous_vec.x) < 0.8f)
                            ? Vector3(1, 0, 0) : Vector3(0, 1, 0);
                    rot_axis = previous_vec.cross(fallback).normalized();
                }

                Quaternion step_rotation(rot_axis, step_angle);
                if (is_global_object) {
                    gizmo_trackball_accumulated_rotation =
                            (step_rotation * gizmo_trackball_accumulated_rotation).normalized();
                } else {
                    gizmo_trackball_accumulated_rotation =
                            (gizmo_trackball_accumulated_rotation * step_rotation).normalized();
                }
                gizmo_rotation_angle += step_angle;
            }

            gizmo_trackball_previous_vector = current_vec;

            Basis accumulated_basis(gizmo_trackball_accumulated_rotation);
            Basis new_basis;
            if (is_global_object) {
                new_basis = accumulated_basis * gizmo_drag_start_transform.basis;
            } else {
                new_basis = gizmo_drag_start_transform.basis * accumulated_basis;
            }
            gizmo_transform.set_basis(new_basis);
        }
        else {
            // === AXIS / VIEW ROTATION (tangent-space signed angle) ===
            Plane ring_plane(normal, origin);
            Vector3 current_hit;
            if (!vfx_editor::ray_vs_plane(ray_origin, ray_dir, ring_plane, current_hit)) return;

            Vector3 current_vec = (current_hit - origin).normalized();
            if (current_vec.length_squared() < 0.0001f) return;
            if (gizmo_drag_initial_vector.length_squared() < 0.0001f) return;

            // Project both vectors onto the ring plane
            Vector3 v0 = gizmo_drag_initial_vector - normal * normal.dot(gizmo_drag_initial_vector);
            Vector3 v1 = current_vec - normal * normal.dot(current_vec);
            if (v0.length_squared() < 0.0001f || v1.length_squared() < 0.0001f) return;
            v0.normalize();
            v1.normalize();

            float dot = v0.dot(v1);
            dot = vfx::clampf(dot, -1.0f, 1.0f);
            float angle = acosf(dot);

            Vector3 cross = v0.cross(v1);
            if (cross.dot(normal) < 0.0f) angle = -angle;

            Vector3 axis_local;
            if (gizmo_drag_axis == GIZMO_X) axis_local = Vector3(1,0,0);
            else if (gizmo_drag_axis == GIZMO_Y) axis_local = Vector3(0,1,0);
            else if (gizmo_drag_axis == GIZMO_Z) axis_local = Vector3(0,0,1);
            else axis_local = Vector3(0,0,1); // view rotation uses Z in view space

            Quaternion rot(axis_local, angle);
            Basis new_basis;
            if (is_global_object) {
                new_basis = Basis(rot) * gizmo_drag_start_transform.basis;   // world-space rotation
            } else {
                new_basis = gizmo_drag_start_transform.basis * Basis(rot);   // local-space rotation
            }
            gizmo_transform.set_basis(new_basis);
            gizmo_rotation_angle = angle;
        }
        _build_gizmo_mesh();
    }
    else if (gizmo_mode == GIZMO_SCALE) {
        Vector3 scale = gizmo_drag_start_scale;
        if (gizmo_drag_axis <= GIZMO_Z) {
            // Use SAME axis logic as gizmo_begin_drag: world axes for global, local columns for local
            Vector3 world_axis = gizmo_drag_axis_direction;
            float current_parameter = 0.0f;
            float current_proj = 0.0f;
            if (gizmo_drag_axis_parameter_valid) {
                if (!gizmo_ray_axis_parameter(ray_origin, ray_dir, gizmo_drag_start_transform.origin,
                        world_axis, current_parameter)) return;
                current_proj = fabs(current_parameter);
            } else {
                current_proj = fabs((hit - origin).dot(world_axis));
            }
            float start_proj = gizmo_drag_start_point.x;

            if (fabs(start_proj) > 0.0001f) {
                float ratio = current_proj / start_proj;
                ratio = vfx::clampf(ratio, 0.001f, 1000.0f);
                scale[gizmo_drag_axis] = gizmo_drag_start_scale[gizmo_drag_axis] * ratio;
            }
        } else if (gizmo_drag_axis == GIZMO_XYZ) {
            float current_dist = (hit - origin).length();
            float start_dist = gizmo_drag_start_point.x;
            if (start_dist > 0.0001f) {
                float ratio = current_dist / start_dist;
                ratio = vfx::clampf(ratio, 0.001f, 1000.0f);
                scale = gizmo_drag_start_scale * ratio;
            }
        }
        scale.x = vfx::clampf(scale.x, 0.001f, 1000.0f);
        scale.y = vfx::clampf(scale.y, 0.001f, 1000.0f);
        scale.z = vfx::clampf(scale.z, 0.001f, 1000.0f);

        // Robust reconstruction: extract rotation from drag-start, re-apply new scale
        // This avoids depending on column lengths of a potentially sheared/drifted basis
        Quaternion rot = gizmo_drag_start_transform.basis.get_rotation_quaternion();
        Basis new_basis(rot);
        new_basis.set_column(0, new_basis.get_column(0) * scale.x);
        new_basis.set_column(1, new_basis.get_column(1) * scale.y);
        new_basis.set_column(2, new_basis.get_column(2) * scale.z);
        gizmo_transform.set_basis(new_basis);
    }

    if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());

    if (edit_mode != MODE_OBJECT && !mesh_edit_verts.empty() && mesh.is_valid()) {
        Transform3D delta = gizmo_transform * gizmo_drag_start_transform.affine_inverse();
        for (size_t i = 0; i < mesh_edit_verts.size(); i++) {
            Vector3 fully_transformed = delta.xform(mesh_edit_initial_positions[i]);
            Vector3 offset = fully_transformed - mesh_edit_initial_positions[i];
            Vector3 new_pos = mesh_edit_initial_positions[i] + offset * mesh_edit_weights[i];
            mesh->set_vertex_position(mesh_edit_verts[i], new_pos);
        }
        if (auto_update) _update_godot_mesh();
        _build_selection_mesh();
        _update_gizmo_for_selection();
        gizmo_drag_changed = true;
        return;
    }

    // Bone branch FIRST: a selected bone owns the gizmo even when the
    // armature's scene node is still the active node. Checking the node
    // first made bone drags move the whole node and the gizmo jump to the
    // node pivot on release.
    if (edit_mode == MODE_OBJECT && selected_bone >= 0 && skeleton.is_valid()) {
        skeleton->update_transforms();

        // Bone model transforms live in SKELETON space (rooted at the armature
        // node), but gizmo_transform is WORLD space (see _get_bone_gizmo_transform).
        // Convert parent_world through the armature transform — otherwise a
        // rotated armature root (e.g. 180° Y, very common) flips drag deltas
        // (move right -> bone moves left) and deforms the skinned mesh.
        Transform3D armature = _get_armature_transform();
        int parent = skeleton->get_bone_parent(selected_bone);
        Transform3D parent_world = (parent >= 0)
            ? armature * skeleton->get_bone_model_transform(parent)
            : armature;
        // Old local transform of the selected bone (kept for basis fallbacks)
        Transform3D old_local;
        {
            Basis rot_basis(skeleton->get_bone_local_rotation(selected_bone));
            rot_basis = rot_basis.scaled(skeleton->get_bone_local_scale(selected_bone));
            old_local.set_basis(rot_basis);
            old_local.set_origin(skeleton->get_bone_local_position(selected_bone));
        }

        // New basis from gizmo (in parent-local space)
        Basis new_basis = (parent_world.affine_inverse() * gizmo_transform).get_basis();

        Transform3D new_local;
        new_local.set_basis(new_basis);

        if (gizmo_mode == GIZMO_TRANSLATE) {
            // Apply the total drag delta absolutely (not incrementally).
            Vector3 delta_world = gizmo_transform.get_origin() - gizmo_drag_start_transform.get_origin();

            if (rigging_mode && !humanoid_landmark_mode && parent >= 0) {
                // A connected bone's head is the parent's tail. Move that
                // shared joint by translating the parent endpoint in its own
                // parent's space. The selected bone's local pose stays fixed,
                // so its head, tail and all descendants travel together
                // without changing the selected bone's length or orientation.
                int grandparent = skeleton->get_bone_parent(parent);
                Transform3D parent_parent_world = (grandparent >= 0)
                    ? armature * skeleton->get_bone_model_transform(grandparent)
                    : armature;
                Vector3 delta_local = parent_parent_world.affine_inverse().basis.xform(delta_world);

                Transform3D moved_parent = gizmo_drag_start_bone_parent_local;
                moved_parent.set_origin(gizmo_drag_start_bone_parent_local.get_origin() + delta_local);
                skeleton->set_bone_pose(parent, moved_parent);

                // Keep the selected bone's own local offset unchanged. Its
                // parent joint movement carries the whole connected branch.
                new_local.set_origin(gizmo_drag_start_bone_local.get_origin());
            } else {
                // Outside Rigging mode retain the existing endpoint/tail
                // translation behaviour exactly as before. Root bones also
                // use this path because they have no parent joint to move.
                Vector3 delta_local = parent_world.affine_inverse().basis.xform(delta_world);
                new_local.set_origin(gizmo_drag_start_bone_local.get_origin() + delta_local);
            }
        }
        else {
            // For rotation/scale: pivot around bone head, from the START pose.
            // new_tail - head = delta_basis * (old_tail - head)
            // In parent-local space: new_local.origin = delta_basis * start_local.origin
            Basis start_basis = gizmo_drag_start_bone_local.get_basis();
            float det = start_basis.determinant();
            if (fabs(det) > 0.0001f) {
                Basis delta_basis = new_basis * start_basis.inverse();
                new_local.set_origin(delta_basis.xform(gizmo_drag_start_bone_local.get_origin()));
            } else {
                new_local.set_origin(gizmo_drag_start_bone_local.get_origin());
            }
        }

        skeleton->set_bone_pose(selected_bone, new_local);


        if (symmetry_enabled) {
            int sym_bone = skeleton->get_symmetric_bone(selected_bone);
            if (sym_bone >= 0) {
                Transform3D mirrored_local = new_local;
                Vector3 pos = mirrored_local.get_origin();
                if (symmetry_axis == 0) pos.x = -pos.x;
                else if (symmetry_axis == 1) pos.y = -pos.y;
                else if (symmetry_axis == 2) pos.z = -pos.z;
                mirrored_local.set_origin(pos);

                if (symmetry_axis == 0) {
                    Basis b = mirrored_local.get_basis();
                    Vector3 euler = b.get_euler();
                    euler.x = -euler.x;
                    euler.z = -euler.z;
                    mirrored_local.set_basis(Basis::from_euler(euler));
                }

                skeleton->set_bone_pose(sym_bone, mirrored_local);
            }
        }

        skeleton->update_transforms();
        gizmo_transform = _get_bone_gizmo_transform(selected_bone);
        if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        _build_skeleton_mesh();
        gizmo_drag_changed = true;

        // Reskin: scene-mode visuals are only rebuilt via _sync_scene_visuals()
        if (scene.is_valid()) {
            mark_scene_dirty();
        } else if (auto_update) {
            _update_godot_mesh();
        }
        return;
    }

    if (edit_mode == MODE_OBJECT && active_scene_node.is_valid()) {
        // gizmo_transform is in world space; convert back to local
        Transform3D global = gizmo_transform;
        Transform3D local = global;
        VFXSceneNode* parent = active_scene_node->get_parent_node();
        if (parent != nullptr) {
            local = parent->get_global_transform().affine_inverse() * global;
        }
        active_scene_node->set_local_transform(local);
        // Read back the authoritative scene-node world transform after the
        // parent-local conversion. The gizmo, pivot marker, mesh visuals and
        // viewport raycast must all follow this exact transform.
        gizmo_transform = active_scene_node->get_global_transform();
        global = gizmo_transform;

        // Multi-select: every other selected node gets the same world-space
        // delta (delta = new_active_global * active_start^-1), converted
        // into its own parent space.
        if (object_drag_start_transforms.size() == selected_scene_nodes.size()
                && object_drag_start_transforms.size() > 1) {
            Transform3D delta = global * object_drag_active_start.affine_inverse();
            for (size_t i = 0; i < selected_scene_nodes.size(); i++) {
                Ref<VFXSceneNode> n = selected_scene_nodes[i];
                if (n.is_null() || n == active_scene_node) continue;
                Transform3D n_global = delta * object_drag_start_transforms[i];
                VFXSceneNode* n_parent = n->get_parent_node();
                Transform3D n_local = n_global;
                if (n_parent != nullptr) {
                    n_local = n_parent->get_global_transform().affine_inverse() * n_global;
                }
                n->set_local_transform(n_local);
            }
        }

        // Immediate transform update — children follow parent without frame delay
        _update_scene_visual_transforms();
        if (gizmo_node) {
            gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        }
        // _update_scene_visual_transforms() also refreshes the pivot marker,
        // keeping it synchronized with the visible mesh during every drag.
        mark_scene_dirty();
        gizmo_drag_changed = true;
        return;
    }
}

void VFXEditorNode::gizmo_end_drag() {
    UtilityFunctions::print("[UNDO-DIAG] C++ gizmo_end_drag changed=", gizmo_drag_changed, " before_empty=", gizmo_undo_before.is_empty());
    if (gizmo_drag_changed && !gizmo_undo_before.is_empty()) {
        Dictionary after = _capture_gizmo_undo_state();
        UtilityFunctions::print("[UNDO-DIAG] C++ emitting gizmo_transform_committed after_kind=", after.get("kind", String("empty")), " after_empty=", after.is_empty());
        String label = gizmo_undo_before.get("label", String("Transform"));
        emit_signal("gizmo_transform_committed", gizmo_undo_before, after, label);
    }
    gizmo_undo_before.clear();
    gizmo_drag_changed = false;
    gizmo_drag_axis = GIZMO_NONE;
    gizmo_is_trackball = false;
    gizmo_rotation_angle = 0.0f;

    // Resync gizmo transform with actual object/bone/mesh selection
    _update_gizmo_for_selection();
    _build_gizmo_mesh();
    if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
    _update_origin_indicator();
    _update_scene_visual_transforms();
}

bool VFXEditorNode::is_gizmo_dragging() const {
    return gizmo_drag_axis != GIZMO_NONE;
}

// ============================================================================
// GIZMO — MESH BUILDING (Godot-style visuals)
// ============================================================================
void VFXEditorNode::_build_gizmo_mesh() {
    if (!gizmo_node) _ensure_gizmo_node();

    Ref<ArrayMesh> am;
    am.instantiate();

    PackedVector3Array verts;
    PackedColorArray cols;
    PackedInt32Array idx;

    float s = gizmo_screen_scale;

    // Godot-style colors
    Color RED    = Color(0.96f, 0.20f, 0.20f, 1.0f);
    Color GREEN  = Color(0.20f, 0.96f, 0.20f, 1.0f);
    Color BLUE   = Color(0.20f, 0.40f, 0.96f, 1.0f);
    Color YELLOW = Color(1.0f, 1.0f, 0.0f, 1.0f);
    Color WHITE  = Color(1.0f, 1.0f, 1.0f, 1.0f);
    Color GRAY   = Color(0.7f, 0.7f, 0.7f, 1.0f);

    if (gizmo_mode == GIZMO_TRANSLATE) {
        float shaft_r = s * 0.015f;
        float cone_h = s * 0.12f;
        float cone_r = s * 0.045f;

        Color cx = (gizmo_hover_axis == GIZMO_X) ? YELLOW : RED;
        Color cy = (gizmo_hover_axis == GIZMO_Y) ? YELLOW : GREEN;
        Color cz = (gizmo_hover_axis == GIZMO_Z) ? YELLOW : BLUE;

        // Shafts
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(s * 0.88f, 0, 0), shaft_r, 8, cx);
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(0, s * 0.88f, 0), shaft_r, 8, cy);
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(0, 0, s * 0.88f), shaft_r, 8, cz);

        // Arrowheads (cones)
        append_cone(verts, cols, idx, Vector3(s, 0, 0), Vector3(1, 0, 0), cone_h, cone_r, 8, cx);
        append_cone(verts, cols, idx, Vector3(0, s, 0), Vector3(0, 1, 0), cone_h, cone_r, 8, cy);
        append_cone(verts, cols, idx, Vector3(0, 0, s), Vector3(0, 0, 1), cone_h, cone_r, 8, cz);

        // Plane handles
        float p1 = s * 0.12f;
        float p2 = s * 0.32f;

        Color cxy = (gizmo_hover_axis == GIZMO_XY) ? Color(YELLOW.r, YELLOW.g, YELLOW.b, 0.9f) : Color(RED.r + GREEN.r, RED.g + GREEN.g, RED.b + GREEN.b, 0.35f) * 0.5f;
        Color cxz = (gizmo_hover_axis == GIZMO_XZ) ? Color(YELLOW.r, YELLOW.g, YELLOW.b, 0.9f) : Color(RED.r + BLUE.r, RED.g + BLUE.g, RED.b + BLUE.b, 0.35f) * 0.5f;
        Color cyz = (gizmo_hover_axis == GIZMO_YZ) ? Color(YELLOW.r, YELLOW.g, YELLOW.b, 0.9f) : Color(GREEN.r + BLUE.r, GREEN.g + BLUE.g, GREEN.b + BLUE.b, 0.35f) * 0.5f;

        vfx_editor::append_triangle(verts, cols, idx, Vector3(p1, p2, 0), Vector3(p2, p1, 0), Vector3(p1, p1, 0), cxy);
        vfx_editor::append_triangle(verts, cols, idx, Vector3(p1, 0, p2), Vector3(p2, 0, p1), Vector3(p1, 0, p1), cxz);
        vfx_editor::append_triangle(verts, cols, idx, Vector3(0, p1, p2), Vector3(0, p2, p1), Vector3(0, p1, p1), cyz);
    }
    else if (gizmo_mode == GIZMO_ROTATE) {
        float ring_r = s * 0.85f;
        float tube = s * 0.018f;

        Color cx = (gizmo_hover_axis == GIZMO_X) ? YELLOW : RED;
        Color cy = (gizmo_hover_axis == GIZMO_Y) ? YELLOW : GREEN;
        Color cz = (gizmo_hover_axis == GIZMO_Z) ? YELLOW : BLUE;
        Color cview = (gizmo_hover_axis == GIZMO_VIEW_ROTATE) ? YELLOW : GRAY;
        Color ctrack = (gizmo_hover_axis == GIZMO_TRACKBALL) ? YELLOW : Color(WHITE.r, WHITE.g, WHITE.b, 0.3f);

        // Axis rings
        vfx_editor::append_ring(verts, cols, idx, Vector3(), Vector3(1,0,0), ring_r, 32, tube, cx);
        vfx_editor::append_ring(verts, cols, idx, Vector3(), Vector3(0,1,0), ring_r, 32, tube, cy);
        vfx_editor::append_ring(verts, cols, idx, Vector3(), Vector3(0,0,1), ring_r, 32, tube, cz);

        // View rotation ring (outer, always perpendicular to camera)
        if (camera) {
            Vector3 cam_dir = _get_visual_gizmo_transform().basis.xform_inv(
                camera->get_global_transform().basis.get_column(2)).normalized();
            vfx_editor::append_ring(verts, cols, idx, Vector3(), cam_dir, s * 1.05f, 48, tube * 0.7f, cview);
        }

        // Trackball indicator (small inner sphere wireframe)
        float track_r = s * 0.08f;
        int track_segs = 16;
        Color track_col = ctrack;
        auto add_track_ring = [&](const Vector3& axis) {
            Vector3 up = fabs(axis.dot(Vector3(0, 1, 0))) < 0.99f ? Vector3(0, 1, 0) : Vector3(1, 0, 0);
            Vector3 right = axis.cross(up).normalized();
            up = right.cross(axis).normalized();
            int base = verts.size();
            for (int i = 0; i <= track_segs; i++) {
                float ang = (float)i / track_segs * 3.14159265f * 2.0f;
                Vector3 p = right * cosf(ang) * track_r + up * sinf(ang) * track_r;
                verts.push_back(p); cols.push_back(track_col);
            }
            for (int i = 0; i < track_segs; i++) {
                idx.push_back(base + i);
                idx.push_back(base + i + 1);
            }
        };
        add_track_ring(Vector3(1, 0, 0));
        add_track_ring(Vector3(0, 1, 0));
        add_track_ring(Vector3(0, 0, 1));

        // === ROTATION DRAG ARC FEEDBACK ===
        if (gizmo_drag_axis != GIZMO_NONE && fabs(gizmo_rotation_angle) > 0.001f) {
            Vector3 normal;
            if (gizmo_drag_axis == GIZMO_X) normal = Vector3(1,0,0);
            else if (gizmo_drag_axis == GIZMO_Y) normal = Vector3(0,1,0);
            else if (gizmo_drag_axis == GIZMO_Z) normal = Vector3(0,0,1);
            else if (gizmo_drag_axis == GIZMO_VIEW_ROTATE) {
                normal = _get_visual_gizmo_transform().basis.xform_inv(
                    camera->get_global_transform().basis.get_column(2)).normalized();
            } else {
                normal = Vector3(0,1,0);
            }

            // Convert world-space initial vector to gizmo-local
            Vector3 local_init = gizmo_drag_initial_vector;
            if (local_init.length_squared() < 0.0001f) local_init = Vector3(1,0,0);

            // Build ring-plane basis
            Vector3 up = fabs(normal.dot(Vector3(0,1,0))) < 0.99f ? Vector3(0,1,0) : Vector3(1,0,0);
            Vector3 right = normal.cross(up).normalized();
            up = right.cross(normal).normalized();

            float start_ang = atan2f(local_init.dot(up), local_init.dot(right));
            float end_ang = start_ang - gizmo_rotation_angle;

            // Filled pie slice (arc)
            int arc_segs = 32;
            Color arc_col = Color(1.0f, 0.95f, 0.3f, 0.25f);
            float arc_r = s * 0.72f;

            int center_idx = verts.size();
            verts.push_back(Vector3()); cols.push_back(arc_col);

            int arc_start = verts.size();
            float step = (end_ang - start_ang) / arc_segs;
            for (int i = 0; i <= arc_segs; i++) {
                float a = start_ang + step * i;
                Vector3 p = (right * cosf(a) + up * sinf(a)) * arc_r;
                verts.push_back(p); cols.push_back(arc_col);
            }
            for (int i = 0; i < arc_segs; i++) {
                idx.push_back(center_idx);
                idx.push_back(arc_start + i);
                idx.push_back(arc_start + i + 1);
            }

            // White radial lines (start + end)
            Color line_col = Color(1.0f, 1.0f, 1.0f, 0.9f);
            Vector3 p_start = (right * cosf(start_ang) + up * sinf(start_ang)) * s * 0.85f;
            Vector3 p_end = (right * cosf(end_ang) + up * sinf(end_ang)) * s * 0.85f;
            float line_r = s * 0.01f;

            vfx_editor::append_cylinder(verts, cols, idx, Vector3(), p_start, line_r, 4, line_col);
            vfx_editor::append_cylinder(verts, cols, idx, Vector3(), p_end, line_r, 4, line_col);
        }
    }
    else if (gizmo_mode == GIZMO_SCALE) {
        float shaft_r = s * 0.015f;
        float box_s = s * 0.07f;

        Color cx = (gizmo_hover_axis == GIZMO_X) ? YELLOW : RED;
        Color cy = (gizmo_hover_axis == GIZMO_Y) ? YELLOW : GREEN;
        Color cz = (gizmo_hover_axis == GIZMO_Z) ? YELLOW : BLUE;
        Color cxyz = (gizmo_hover_axis == GIZMO_XYZ) ? YELLOW : WHITE;

        // Shafts
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(s, 0, 0), shaft_r, 8, cx);
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(0, s, 0), shaft_r, 8, cy);
        vfx_editor::append_cylinder(verts, cols, idx, Vector3(), Vector3(0, 0, s), shaft_r, 8, cz);

        // Boxes at tips
        vfx_editor::append_box(verts, cols, idx, Vector3(s, 0, 0), box_s, cx);
        vfx_editor::append_box(verts, cols, idx, Vector3(0, s, 0), box_s, cy);
        vfx_editor::append_box(verts, cols, idx, Vector3(0, 0, s), box_s, cz);
        vfx_editor::append_box(verts, cols, idx, Vector3(), box_s * 0.8f, cxyz);
    }

    if (verts.size() > 0) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        arrays[Mesh::ARRAY_VERTEX] = verts;
        arrays[Mesh::ARRAY_COLOR] = cols;
        arrays[Mesh::ARRAY_INDEX] = idx;
        am->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
    }

    Ref<StandardMaterial3D> mat;
    mat.instantiate();
    mat->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
    mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
    mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
    mat->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
    gizmo_node->set_material_override(mat);
    gizmo_node->set_mesh(am);
    gizmo_node->set_global_transform(_get_visual_gizmo_transform());
}



// ============================================================================
// PROPORTIONAL EDITING — FALLOFF & CURSOR
// ============================================================================

float VFXEditorNode::_falloff_weight(float t) const {
    t = vfx::clampf(t, 0.0f, 1.0f);
    switch (falloff_mode) {
        case FALLOFF_SMOOTH:
            return 1.0f - t * t * (3.0f - 2.0f * t);
        case FALLOFF_SPHERE:
            return sqrtf(vfx::clampf(1.0f - t * t, 0.0f, 1.0f));
        case FALLOFF_ROOT:
            return 1.0f - sqrtf(t);
        case FALLOFF_INVERSE_SQUARE:
            return (1.0f - t) * (1.0f - t);
        case FALLOFF_SHARP:
            return 1.0f - t * t;
        case FALLOFF_LINEAR:
            return 1.0f - t;
        case FALLOFF_CONSTANT:
            return 1.0f;
        case FALLOFF_RANDOM: {
            float r = (float)rand() / (float)RAND_MAX;
            return r * (1.0f - t);
        }
        default:
            return 1.0f - t;
    }
}

void VFXEditorNode::_ensure_proportional_cursor() {
    if (!proportional_cursor) {
        proportional_cursor = memnew(MeshInstance3D);
        proportional_cursor->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        proportional_cursor->set_visible(false);
        add_child(proportional_cursor);
        proportional_cursor->set_owner(this);
    }
}

void VFXEditorNode::_update_proportional_cursor() {
    _ensure_proportional_cursor();
    if (!proportional_cursor) return;

    bool show = proportional_editing && edit_mode != MODE_OBJECT && (selected_vertex >= 0 || selected_edge >= 0 || selected_face >= 0);
    if (!show) {
        proportional_cursor->set_visible(false);
        return;
    }

    Ref<ArrayMesh> am;
    am.instantiate();
    PackedVector3Array verts;
    PackedColorArray cols;
    PackedInt32Array idx;

    int rings = 16;
    int segs = 32;
    float r = proportional_radius;
    Color col(0.2f, 0.8f, 1.0f, 0.5f);

    auto add_ring = [&](const Vector3& axis, float radius) {
        Vector3 up = fabs(axis.dot(Vector3(0, 1, 0))) < 0.99f ? Vector3(0, 1, 0) : Vector3(1, 0, 0);
        Vector3 right = axis.cross(up).normalized();
        up = right.cross(axis).normalized();

        int base = verts.size();
        for (int i = 0; i <= segs; i++) {
            float ang = (float)i / segs * 3.14159265f * 2.0f;
            Vector3 p = right * cosf(ang) * radius + up * sinf(ang) * radius;
            verts.push_back(p);
            cols.push_back(col);
        }
        for (int i = 0; i < segs; i++) {
            idx.push_back(base + i);
            idx.push_back(base + i + 1);
        }
    };

    add_ring(Vector3(1, 0, 0), r);
    add_ring(Vector3(0, 1, 0), r);
    add_ring(Vector3(0, 0, 1), r);

    if (verts.size() > 0) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        arrays[Mesh::ARRAY_VERTEX] = verts;
        arrays[Mesh::ARRAY_COLOR] = cols;
        arrays[Mesh::ARRAY_INDEX] = idx;
        am->add_surface_from_arrays(Mesh::PRIMITIVE_LINES, arrays);
    }

    Ref<StandardMaterial3D> mat;
    mat.instantiate();
    mat->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
    mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
    mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
    proportional_cursor->set_material_override(mat);
    proportional_cursor->set_mesh(am);

    Vector3 center = gizmo_transform.get_origin();
    proportional_cursor->set_position(center);
    proportional_cursor->set_visible(true);
}