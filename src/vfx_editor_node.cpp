#include "vfx_editor_node.h"
#include "vfx_editor_utils.h"
#include "vfx_gltf_exporter.h"
#include "vfx_texture_painter.h"
#include "vfx_scene_tree_panel.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <vector>
#include <unordered_set>

using namespace godot;

// ============================================================================
// BINDINGS
// ============================================================================
void VFXEditorNode::_bind_methods() {
    ClassDB::bind_method(D_METHOD("refresh_scene"), &VFXEditorNode::refresh_scene);
    ClassDB::bind_method(D_METHOD("set_vfx_mesh", "mesh"), &VFXEditorNode::set_vfx_mesh);
    ClassDB::bind_method(D_METHOD("get_vfx_mesh"), &VFXEditorNode::get_vfx_mesh);
    ClassDB::bind_method(D_METHOD("refresh_mesh"), &VFXEditorNode::refresh_mesh);

    ClassDB::bind_method(D_METHOD("set_gizmo_priority", "priority"), &VFXEditorNode::set_gizmo_priority);
    ClassDB::bind_method(D_METHOD("get_gizmo_priority"), &VFXEditorNode::get_gizmo_priority);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gizmo_priority", PROPERTY_HINT_RANGE, "0,1,0.05"), "set_gizmo_priority", "get_gizmo_priority");
    ClassDB::bind_method(D_METHOD("set_vfx_skeleton", "sk"), &VFXEditorNode::set_vfx_skeleton);
    ClassDB::bind_method(D_METHOD("get_vfx_skeleton"), &VFXEditorNode::get_vfx_skeleton);
    ClassDB::bind_method(D_METHOD("create_mixamo_skeleton"), &VFXEditorNode::create_mixamo_skeleton);
    ClassDB::bind_method(D_METHOD("set_gizmo_screen_scale", "scale"), &VFXEditorNode::set_gizmo_screen_scale);
    ClassDB::bind_method(D_METHOD("get_gizmo_screen_scale"), &VFXEditorNode::get_gizmo_screen_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gizmo_screen_scale"), "set_gizmo_screen_scale", "get_gizmo_screen_scale");

    ClassDB::bind_method(D_METHOD("set_vfx_skin", "skin"), &VFXEditorNode::set_vfx_skin);
    ClassDB::bind_method(D_METHOD("get_vfx_skin"), &VFXEditorNode::get_vfx_skin);
    ClassDB::bind_method(D_METHOD("auto_weight"), &VFXEditorNode::auto_weight);
    ClassDB::bind_method(D_METHOD("set_gizmo_local", "local"), &VFXEditorNode::set_gizmo_local);
    ClassDB::bind_method(D_METHOD("get_gizmo_local"), &VFXEditorNode::get_gizmo_local);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "gizmo_local"), "set_gizmo_local", "get_gizmo_local");

    ClassDB::bind_method(D_METHOD("set_vfx_animator", "anim"), &VFXEditorNode::set_vfx_animator);
    ClassDB::bind_method(D_METHOD("get_vfx_animator"), &VFXEditorNode::get_vfx_animator);
    ClassDB::bind_method(D_METHOD("clear_vfx_animation_context"), &VFXEditorNode::clear_vfx_animation_context);
    ClassDB::bind_method(D_METHOD("apply_animation_frame"), &VFXEditorNode::apply_animation_frame);
    ClassDB::bind_method(D_METHOD("set_animator_auto_apply", "enabled"), &VFXEditorNode::set_animator_auto_apply);
    ClassDB::bind_method(D_METHOD("get_animator_auto_apply"), &VFXEditorNode::get_animator_auto_apply);

    ClassDB::bind_method(D_METHOD("set_show_skeleton", "show"), &VFXEditorNode::set_show_skeleton);
    ClassDB::bind_method(D_METHOD("get_show_skeleton"), &VFXEditorNode::get_show_skeleton);
    ClassDB::bind_method(D_METHOD("set_show_weights", "show"), &VFXEditorNode::set_show_weights);
    ClassDB::bind_method(D_METHOD("get_show_weights"), &VFXEditorNode::get_show_weights);
    ClassDB::bind_method(D_METHOD("set_visualize_bone", "idx"), &VFXEditorNode::set_visualize_bone);
    ClassDB::bind_method(D_METHOD("get_visualize_bone"), &VFXEditorNode::get_visualize_bone);
    ClassDB::bind_method(D_METHOD("set_auto_update", "auto_up"), &VFXEditorNode::set_auto_update);
    ClassDB::bind_method(D_METHOD("get_auto_update"), &VFXEditorNode::get_auto_update);
    ClassDB::bind_method(D_METHOD("set_bone_shaft_mesh", "mesh"), &VFXEditorNode::set_bone_shaft_mesh);
    ClassDB::bind_method(D_METHOD("get_bone_shaft_mesh"), &VFXEditorNode::get_bone_shaft_mesh);
    ClassDB::bind_method(D_METHOD("set_bone_joint_mesh", "mesh"), &VFXEditorNode::set_bone_joint_mesh);
    ClassDB::bind_method(D_METHOD("get_bone_joint_mesh"), &VFXEditorNode::get_bone_joint_mesh);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "bone_shaft_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_bone_shaft_mesh", "get_bone_shaft_mesh");
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "bone_joint_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_bone_joint_mesh", "get_bone_joint_mesh");

    ClassDB::bind_method(D_METHOD("set_bone_shaft_radius", "radius"), &VFXEditorNode::set_bone_shaft_radius);
    ClassDB::bind_method(D_METHOD("get_bone_shaft_radius"), &VFXEditorNode::get_bone_shaft_radius);
    ClassDB::bind_method(D_METHOD("set_bone_joint_radius", "radius"), &VFXEditorNode::set_bone_joint_radius);
    ClassDB::bind_method(D_METHOD("get_bone_joint_radius"), &VFXEditorNode::get_bone_joint_radius);
    ClassDB::bind_method(D_METHOD("set_bone_tip_radius", "radius"), &VFXEditorNode::set_bone_tip_radius);
    ClassDB::bind_method(D_METHOD("get_bone_tip_radius"), &VFXEditorNode::get_bone_tip_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bone_shaft_radius", PROPERTY_HINT_RANGE, "0.001,0.5,0.001,or_greater"), "set_bone_shaft_radius", "get_bone_shaft_radius");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bone_joint_radius", PROPERTY_HINT_RANGE, "0.001,0.5,0.001,or_greater"), "set_bone_joint_radius", "get_bone_joint_radius");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bone_tip_radius", PROPERTY_HINT_RANGE, "0.001,0.5,0.001,or_greater"), "set_bone_tip_radius", "get_bone_tip_radius");

    ClassDB::bind_method(D_METHOD("set_brush_cursor", "world_pos", "radius"), &VFXEditorNode::set_brush_cursor);
    ClassDB::bind_method(D_METHOD("clear_brush_cursor"), &VFXEditorNode::clear_brush_cursor);
    ClassDB::bind_method(D_METHOD("raycast_mesh", "ray_origin", "ray_dir", "max_dist"), &VFXEditorNode::raycast_mesh);

    ClassDB::bind_method(D_METHOD("export_glb", "filepath"), &VFXEditorNode::export_glb);
    ClassDB::bind_method(D_METHOD("export_glb_animated", "filepath", "clip_idx"), &VFXEditorNode::export_glb_animated);
    ClassDB::bind_method(D_METHOD("export_vat", "filepath", "frame_count", "fps"), &VFXEditorNode::export_vat);

    ClassDB::bind_method(D_METHOD("create_demo_cube"), &VFXEditorNode::create_demo_cube);
    ClassDB::bind_method(D_METHOD("create_demo_character"), &VFXEditorNode::create_demo_character);

    ClassDB::bind_method(D_METHOD("create_primitive", "primitive_type", "params"), &VFXEditorNode::create_primitive);
    ClassDB::bind_method(D_METHOD("add_primitive_to_scene", "primitive_type", "params", "parent"), &VFXEditorNode::add_primitive_to_scene, DEFVAL(Ref<VFXSceneNode>()));
    ClassDB::bind_method(D_METHOD("update_last_primitive", "params"), &VFXEditorNode::update_last_primitive);
    ClassDB::bind_method(D_METHOD("has_last_primitive"), &VFXEditorNode::has_last_primitive);
    ClassDB::bind_method(D_METHOD("get_last_primitive_type"), &VFXEditorNode::get_last_primitive_type);
    ClassDB::bind_method(D_METHOD("get_last_primitive_params"), &VFXEditorNode::get_last_primitive_params);

    // === MODELING ===
    ClassDB::bind_method(D_METHOD("extrude_selected_face", "distance"), &VFXEditorNode::extrude_selected_face);
    ClassDB::bind_method(D_METHOD("inset_selected_face", "amount"), &VFXEditorNode::inset_selected_face);
    ClassDB::bind_method(D_METHOD("delete_selected_face"), &VFXEditorNode::delete_selected_face);
    ClassDB::bind_method(D_METHOD("subdivide_selected_face"), &VFXEditorNode::subdivide_selected_face);
    ClassDB::bind_method(D_METHOD("flip_normals"), &VFXEditorNode::flip_normals);
    ClassDB::bind_method(D_METHOD("mesh_cleanup"), &VFXEditorNode::mesh_cleanup);

    // === CURVE ===
    ClassDB::bind_method(D_METHOD("create_curve_tube", "points", "radius", "segments", "rings"), &VFXEditorNode::create_curve_tube);
    ClassDB::bind_method(D_METHOD("create_curve_ribbon", "points", "width", "segments"), &VFXEditorNode::create_curve_ribbon);
    ClassDB::bind_method(D_METHOD("set_active_curve", "curve"), &VFXEditorNode::set_active_curve);
    ClassDB::bind_method(D_METHOD("get_active_curve"), &VFXEditorNode::get_active_curve);
    ClassDB::bind_method(D_METHOD("curve_to_mesh", "radius", "segments", "rings"), &VFXEditorNode::curve_to_mesh);

    ClassDB::bind_method(D_METHOD("set_gizmo_mode", "mode"), &VFXEditorNode::set_gizmo_mode);
    ClassDB::bind_method(D_METHOD("set_rigging_mode", "enabled"), &VFXEditorNode::set_rigging_mode);
    ClassDB::bind_method(D_METHOD("get_rigging_mode"), &VFXEditorNode::get_rigging_mode);
    ClassDB::bind_method(D_METHOD("set_humanoid_landmark_mode", "enabled"), &VFXEditorNode::set_humanoid_landmark_mode);
    ClassDB::bind_method(D_METHOD("get_humanoid_landmark_mode"), &VFXEditorNode::get_humanoid_landmark_mode);
    ClassDB::bind_method(D_METHOD("get_gizmo_mode"), &VFXEditorNode::get_gizmo_mode);
    ClassDB::bind_method(D_METHOD("set_gizmo_transform", "t"), &VFXEditorNode::set_gizmo_transform);
    ClassDB::bind_method(D_METHOD("get_gizmo_transform"), &VFXEditorNode::get_gizmo_transform);
    ClassDB::bind_method(D_METHOD("raycast_gizmo", "ray_origin", "ray_dir"), &VFXEditorNode::raycast_gizmo);
    ClassDB::bind_method(D_METHOD("gizmo_begin_drag", "axis", "ray_origin", "ray_dir"), &VFXEditorNode::gizmo_begin_drag);
    ClassDB::bind_method(D_METHOD("gizmo_drag", "ray_origin", "ray_dir"), &VFXEditorNode::gizmo_drag);
    ClassDB::bind_method(D_METHOD("gizmo_end_drag"), &VFXEditorNode::gizmo_end_drag);
    ClassDB::bind_method(D_METHOD("is_gizmo_dragging"), &VFXEditorNode::is_gizmo_dragging);
    ClassDB::bind_method(D_METHOD("set_gizmo_locked", "locked"), &VFXEditorNode::set_gizmo_locked);
    ClassDB::bind_method(D_METHOD("get_gizmo_locked"), &VFXEditorNode::get_gizmo_locked);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "gizmo_locked"), "set_gizmo_locked", "get_gizmo_locked");

    ClassDB::bind_method(D_METHOD("set_bone_selection_radius", "radius"), &VFXEditorNode::set_bone_selection_radius);
    ClassDB::bind_method(D_METHOD("get_bone_selection_radius"), &VFXEditorNode::get_bone_selection_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bone_selection_radius"), "set_bone_selection_radius", "get_bone_selection_radius");

    ClassDB::bind_method(D_METHOD("set_selected_bone", "idx"), &VFXEditorNode::set_selected_bone);
    ClassDB::bind_method(D_METHOD("get_selected_bone"), &VFXEditorNode::get_selected_bone);
    ClassDB::bind_method(D_METHOD("raycast_bone", "ray_origin", "ray_dir"), &VFXEditorNode::raycast_bone);

    ClassDB::bind_method(D_METHOD("set_camera", "camera"), &VFXEditorNode::set_camera);
    ClassDB::bind_method(D_METHOD("get_camera"), &VFXEditorNode::get_camera);
    ClassDB::bind_method(D_METHOD("set_select_pixel_tolerance", "px"), &VFXEditorNode::set_select_pixel_tolerance);
    ClassDB::bind_method(D_METHOD("get_select_pixel_tolerance"), &VFXEditorNode::get_select_pixel_tolerance);
    ClassDB::bind_method(D_METHOD("set_gizmo_select_pixel_tolerance", "px"), &VFXEditorNode::set_gizmo_select_pixel_tolerance);
    ClassDB::bind_method(D_METHOD("get_gizmo_select_pixel_tolerance"), &VFXEditorNode::get_gizmo_select_pixel_tolerance);
    ClassDB::bind_method(D_METHOD("screen_select_vertex", "screen_pos"), &VFXEditorNode::screen_select_vertex);
    ClassDB::bind_method(D_METHOD("screen_select_edge", "screen_pos"), &VFXEditorNode::screen_select_edge);
    ClassDB::bind_method(D_METHOD("screen_select_face", "screen_pos"), &VFXEditorNode::screen_select_face);
    ClassDB::bind_method(D_METHOD("screen_select_box", "screen_rect"), &VFXEditorNode::screen_select_box);
    ClassDB::bind_method(D_METHOD("box_select", "screen_rect"), &VFXEditorNode::box_select);
    ClassDB::bind_method(D_METHOD("screen_raycast_gizmo", "screen_pos"), &VFXEditorNode::screen_raycast_gizmo);

    ClassDB::bind_method(D_METHOD("on_touch_down", "ray_origin", "ray_dir", "screen_pos"), &VFXEditorNode::on_touch_down);
    ClassDB::bind_method(D_METHOD("on_touch_up"), &VFXEditorNode::on_touch_up);
    ClassDB::bind_method(D_METHOD("on_touch_drag", "ray_origin", "ray_dir"), &VFXEditorNode::on_touch_drag);
    ClassDB::bind_method(D_METHOD("restore_gizmo_undo_state", "state"), &VFXEditorNode::restore_gizmo_undo_state);
    ADD_SIGNAL(MethodInfo("gizmo_transform_committed",
        PropertyInfo(Variant::DICTIONARY, "before"),
        PropertyInfo(Variant::DICTIONARY, "after"),
        PropertyInfo(Variant::STRING, "label")));

    ClassDB::bind_integer_constant(get_class_static(), "", "GIZMO_TRANSLATE", GIZMO_TRANSLATE);
    ClassDB::bind_integer_constant(get_class_static(), "", "GIZMO_ROTATE", GIZMO_ROTATE);
    ClassDB::bind_integer_constant(get_class_static(), "", "GIZMO_SCALE", GIZMO_SCALE);

    // === EDIT MODE ===
    ClassDB::bind_method(D_METHOD("set_edit_mode", "mode"), &VFXEditorNode::set_edit_mode);
    ClassDB::bind_method(D_METHOD("get_edit_mode"), &VFXEditorNode::get_edit_mode);
    ClassDB::bind_method(D_METHOD("set_show_wireframe", "show"), &VFXEditorNode::set_show_wireframe);
    ClassDB::bind_method(D_METHOD("get_show_wireframe"), &VFXEditorNode::get_show_wireframe);
    ClassDB::bind_method(D_METHOD("set_viewport_shading_mode", "mode"), &VFXEditorNode::set_viewport_shading_mode);
    ClassDB::bind_method(D_METHOD("get_viewport_shading_mode"), &VFXEditorNode::get_viewport_shading_mode);
    ClassDB::bind_method(D_METHOD("set_viewport_custom_shader", "shader"), &VFXEditorNode::set_viewport_custom_shader);
    ClassDB::bind_method(D_METHOD("get_viewport_custom_shader"), &VFXEditorNode::get_viewport_custom_shader);
    ClassDB::bind_integer_constant(get_class_static(), "", "VIEWPORT_SHADING_SOLID", VIEWPORT_SHADING_SOLID);
    ClassDB::bind_integer_constant(get_class_static(), "", "VIEWPORT_SHADING_MATERIAL_COLOR", VIEWPORT_SHADING_MATERIAL_COLOR);
    ClassDB::bind_integer_constant(get_class_static(), "", "VIEWPORT_SHADING_TEXTURED", VIEWPORT_SHADING_TEXTURED);
    ClassDB::bind_integer_constant(get_class_static(), "", "VIEWPORT_SHADING_CUSTOM_GDSHADER", VIEWPORT_SHADING_CUSTOM_GDSHADER);
    ClassDB::bind_method(D_METHOD("clear_selection"), &VFXEditorNode::clear_selection);
    ClassDB::bind_method(D_METHOD("select_all"), &VFXEditorNode::select_all);
    ClassDB::bind_method(D_METHOD("deselect_all"), &VFXEditorNode::deselect_all);
    ClassDB::bind_method(D_METHOD("invert_selection"), &VFXEditorNode::invert_selection);
    ClassDB::bind_method(D_METHOD("get_selected_face"), &VFXEditorNode::get_selected_face);
    ClassDB::bind_method(D_METHOD("get_selected_edge"), &VFXEditorNode::get_selected_edge);
    ClassDB::bind_method(D_METHOD("get_selected_vertex"), &VFXEditorNode::get_selected_vertex);
    ClassDB::bind_method(D_METHOD("raycast_select", "ray_origin", "ray_dir"), &VFXEditorNode::raycast_select);

    // === SELECTION MODE ===
    ClassDB::bind_method(D_METHOD("set_selection_mode", "mode"), &VFXEditorNode::set_selection_mode);
    ClassDB::bind_method(D_METHOD("get_selection_mode"), &VFXEditorNode::get_selection_mode);
    ClassDB::bind_method(D_METHOD("is_face_selected", "idx"), &VFXEditorNode::is_face_selected);
    ClassDB::bind_method(D_METHOD("is_edge_selected", "idx"), &VFXEditorNode::is_edge_selected);
    ClassDB::bind_method(D_METHOD("is_vertex_selected", "idx"), &VFXEditorNode::is_vertex_selected);
    ClassDB::bind_method(D_METHOD("get_selected_faces"), &VFXEditorNode::get_selected_faces);
    ClassDB::bind_method(D_METHOD("get_selected_edges"), &VFXEditorNode::get_selected_edges);
    ClassDB::bind_method(D_METHOD("get_selected_vertices"), &VFXEditorNode::get_selected_vertices);

    ADD_PROPERTY(PropertyInfo(Variant::INT, "selection_mode", PROPERTY_HINT_ENUM, "Single,Multi,Loop"), "set_selection_mode", "get_selection_mode");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gizmo_select_pixel_tolerance"), "set_gizmo_select_pixel_tolerance", "get_gizmo_select_pixel_tolerance");

    ClassDB::bind_method(D_METHOD("set_proportional_editing_enabled", "enabled"), &VFXEditorNode::set_proportional_editing_enabled);
    ClassDB::bind_method(D_METHOD("get_proportional_editing_enabled"), &VFXEditorNode::get_proportional_editing_enabled);
    ClassDB::bind_method(D_METHOD("set_proportional_radius", "radius"), &VFXEditorNode::set_proportional_radius);
    ClassDB::bind_method(D_METHOD("get_proportional_radius"), &VFXEditorNode::get_proportional_radius);
    ClassDB::bind_method(D_METHOD("set_falloff_mode", "mode"), &VFXEditorNode::set_falloff_mode);
    ClassDB::bind_method(D_METHOD("get_falloff_mode"), &VFXEditorNode::get_falloff_mode);

    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "proportional_editing"), "set_proportional_editing_enabled", "get_proportional_editing_enabled");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "proportional_radius"), "set_proportional_radius", "get_proportional_radius");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "falloff_mode", PROPERTY_HINT_ENUM, "Smooth,Sphere,Root,Inverse Square,Sharp,Linear,Constant,Random"), "set_falloff_mode", "get_falloff_mode");

    BIND_ENUM_CONSTANT(FALLOFF_SMOOTH);
    BIND_ENUM_CONSTANT(FALLOFF_SPHERE);
    BIND_ENUM_CONSTANT(FALLOFF_ROOT);
    BIND_ENUM_CONSTANT(FALLOFF_INVERSE_SQUARE);
    BIND_ENUM_CONSTANT(FALLOFF_SHARP);
    BIND_ENUM_CONSTANT(FALLOFF_LINEAR);
    BIND_ENUM_CONSTANT(FALLOFF_CONSTANT);
    BIND_ENUM_CONSTANT(FALLOFF_RANDOM);

    BIND_ENUM_CONSTANT(SELECTION_MODE_SINGLE);
    BIND_ENUM_CONSTANT(SELECTION_MODE_MULTI);
    BIND_ENUM_CONSTANT(SELECTION_MODE_LOOP);

    BIND_ENUM_CONSTANT(MERGE_AT_CENTER);
    BIND_ENUM_CONSTANT(MERGE_AT_CURSOR);
    BIND_ENUM_CONSTANT(MERGE_AT_ACTIVE);
    BIND_ENUM_CONSTANT(MERGE_BY_DISTANCE);

    // === MODELING (selection-aware) ===
    ClassDB::bind_method(D_METHOD("extrude_selection", "distance"), &VFXEditorNode::extrude_selection);
    ClassDB::bind_method(D_METHOD("inset_selection", "amount"), &VFXEditorNode::inset_selection);
    ClassDB::bind_method(D_METHOD("delete_selection"), &VFXEditorNode::delete_selection);
    ClassDB::bind_method(D_METHOD("subdivide_selection"), &VFXEditorNode::subdivide_selection);
    ClassDB::bind_method(D_METHOD("bevel_selection", "amount"), &VFXEditorNode::bevel_selection);
    ClassDB::bind_method(D_METHOD("knife_selection", "p0", "p1"), &VFXEditorNode::knife_selection);
    ClassDB::bind_method(D_METHOD("merge_selected_vertices", "at_active"), &VFXEditorNode::merge_selected_vertices, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("join_selected_objects"), &VFXEditorNode::join_selected_objects);
    ClassDB::bind_method(D_METHOD("merge_selected_geometry", "merge_mode", "distance", "cursor_position"),
        &VFXEditorNode::merge_selected_geometry, DEFVAL(MERGE_AT_CENTER), DEFVAL(0.001f), DEFVAL(Vector3()));
    ClassDB::bind_method(D_METHOD("dissolve_selected_edges"), &VFXEditorNode::dissolve_selected_edges);
    ClassDB::bind_method(D_METHOD("select_edge_loop"), &VFXEditorNode::select_edge_loop);
    ClassDB::bind_method(D_METHOD("select_edge_ring"), &VFXEditorNode::select_edge_ring);
    ADD_SIGNAL(MethodInfo("mesh_changed", PropertyInfo(Variant::OBJECT, "mesh")));

    // === ENUMS ===
    ClassDB::bind_integer_constant(get_class_static(), "", "MODE_OBJECT", MODE_OBJECT);
    ClassDB::bind_integer_constant(get_class_static(), "", "MODE_VERTEX", MODE_VERTEX);
    ClassDB::bind_integer_constant(get_class_static(), "", "MODE_EDGE", MODE_EDGE);
    ClassDB::bind_integer_constant(get_class_static(), "", "MODE_FACE", MODE_FACE);

    // === TEXTURE PAINTER ===
    ClassDB::bind_method(D_METHOD("set_texture_painter", "p"), &VFXEditorNode::set_texture_painter);
    ClassDB::bind_method(D_METHOD("get_texture_painter"), &VFXEditorNode::get_texture_painter);
    ClassDB::bind_method(D_METHOD("paint_at", "ray_origin", "ray_dir"), &VFXEditorNode::paint_at);
    ClassDB::bind_method(D_METHOD("set_paint_material", "mat"), &VFXEditorNode::set_paint_material);
    ClassDB::bind_method(D_METHOD("get_paint_material"), &VFXEditorNode::get_paint_material);


    // === SYMMETRY ===
    ClassDB::bind_method(D_METHOD("set_symmetry_enabled", "enabled"), &VFXEditorNode::set_symmetry_enabled);
    ClassDB::bind_method(D_METHOD("get_symmetry_enabled"), &VFXEditorNode::get_symmetry_enabled);
    ClassDB::bind_method(D_METHOD("set_symmetry_axis", "axis"), &VFXEditorNode::set_symmetry_axis);
    ClassDB::bind_method(D_METHOD("get_symmetry_axis"), &VFXEditorNode::get_symmetry_axis);

    // === SCENE TREE ===
    ClassDB::bind_method(D_METHOD("set_scene", "scene"), &VFXEditorNode::set_scene);
    ClassDB::bind_method(D_METHOD("get_scene"), &VFXEditorNode::get_scene);
    ClassDB::bind_method(D_METHOD("set_active_scene_node", "node"), &VFXEditorNode::set_active_scene_node);
    ClassDB::bind_method(D_METHOD("get_active_scene_node"), &VFXEditorNode::get_active_scene_node);
    ClassDB::bind_method(D_METHOD("set_scene_nodes_selected", "nodes"), &VFXEditorNode::set_scene_nodes_selected);
    ClassDB::bind_method(D_METHOD("get_selected_scene_nodes"), &VFXEditorNode::get_selected_scene_nodes);
    ClassDB::bind_method(D_METHOD("clear_scene_node_selection"), &VFXEditorNode::clear_scene_node_selection);
    ClassDB::bind_method(D_METHOD("is_scene_node_selected", "node"), &VFXEditorNode::is_scene_node_selected);
    ClassDB::bind_method(D_METHOD("import_model", "filepath", "parent"), &VFXEditorNode::import_model, DEFVAL(Ref<VFXSceneNode>()));
    ClassDB::bind_method(D_METHOD("raycast_scene_node", "ray_origin", "ray_dir"), &VFXEditorNode::raycast_scene_node);

    ClassDB::bind_integer_constant(get_class_static(), "", "SCENE_NODE_HIT", SCENE_NODE_HIT);
    ClassDB::bind_integer_constant(get_class_static(), "", "MESH_ELEMENT_HIT", MESH_ELEMENT_HIT);
}

// ============================================================================
// LIFECYCLE
// ============================================================================
VFXEditorNode::VFXEditorNode() {
    base_material.instantiate();
    // Modeling/VFX fallback material: neutral Blender-like viewport gray.
    // VFXMesh supplies white vertex colors when COLOR_0 is absent, so enabling
    // vertex color keeps the fallback gray while honoring authored vertex colors.
    base_material->set_albedo(Color(0.58f, 0.58f, 0.58f, 1.0f));
    base_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_PER_PIXEL);
    // Blender's default solid viewport does not cull backfaces.
    // Imported glTF materials still use their own doubleSided setting below.
    base_material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
    base_material->set_metallic(0.0f);
    base_material->set_roughness(0.78f);
    base_material->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);

    // Dedicated Solid viewport mode: a uniform neutral gray, independent of
    // imported vertex colors or textures.
    solid_viewport_material.instantiate();
    solid_viewport_material->set_albedo(Color(0.58f, 0.58f, 0.58f, 1.0f));
    solid_viewport_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_PER_PIXEL);
    solid_viewport_material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
    solid_viewport_material->set_metallic(0.0f);
    solid_viewport_material->set_roughness(0.78f);
    solid_viewport_material->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, false);

    weight_material.instantiate();
    weight_material->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
    weight_material->set_shading_mode(StandardMaterial3D::SHADING_MODE_PER_PIXEL);
    weight_material->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
}

VFXEditorNode::~VFXEditorNode() {}

void VFXEditorNode::_notification(int p_what) {
    if (p_what == NOTIFICATION_ENTER_TREE) {
        set_process(true);
        _ensure_mesh_instance();
        _ensure_brush_cursor();
        _ensure_gizmo_node();
        _ensure_skeleton_visual();
        _ensure_selection_visual();
        _ensure_scene_container();
        _ensure_origin_indicator();

        // Create scene tree panel (hidden by default, UI script toggles visibility)
        /*
        if (!scene_tree_panel) {
            scene_tree_panel = memnew(VFXSceneTreePanel);
            scene_tree_panel->set_name("SceneTreePanel");
            scene_tree_panel->set_visible(false); // UI layer controls this
            scene_tree_panel->connect("node_selected", callable_mp(this, &VFXEditorNode::_on_scene_node_selected));
            add_child(scene_tree_panel);
            scene_tree_panel->set_owner(this);
        }
        */
    }
    if (p_what == NOTIFICATION_PROCESS) {
        _update_gizmo_scale();
        _update_origin_indicator();

        // CRITICAL: mesh_instance must NEVER be visible in scene mode
        if (mesh_instance) {
            mesh_instance->set_visible(!scene.is_valid());
        }

        if (playback_animator.is_valid() && playback_animator->is_clip_playing()) {
            playback_animator->advance(get_process_delta_time());
            if (animator_auto_apply) {
                apply_animation_frame();
            }
        }

        // Scene visuals: update transforms every frame (cheap), full rebuild only when dirty
        if (scene.is_valid()) {
            _update_scene_visual_transforms();
            if (scene_visuals_dirty) {
                scene_visuals_dirty = false;
                animation_visuals_dirty = false;
                _sync_scene_visuals();
            } else if (animation_visuals_dirty) {
                animation_visuals_dirty = false;
                _sync_animated_node_visual_recursive(scene->get_root(), playback_skeleton);
            }
        } else if (mesh.is_valid() && auto_update) {
            _update_godot_mesh();
        }


        if (show_skeleton && skeleton.is_valid() && skeleton->get_bone_count() > 0) {
            _build_skeleton_mesh();
            if (skel_visual) skel_visual->set_visible(true);
        } else if (skel_visual) {
            skel_visual->set_visible(false);
        }

        if (mesh.is_valid() && show_wireframe) {
            _build_selection_mesh();
            if (selection_visual) selection_visual->set_visible(true);
        } else if (selection_visual) {
            selection_visual->set_visible(false);
        }
    }
}




void VFXEditorNode::set_gizmo_locked(bool locked) {
    gizmo_locked = locked;
    _update_gizmo_visibility();
}
bool VFXEditorNode::get_gizmo_locked() const {
    return gizmo_locked;
}

// ============================================================================
// INTERNAL â€” ENSURE CHILD NODES
// ============================================================================
void VFXEditorNode::_ensure_mesh_instance() {
    if (!mesh_instance) {
        mesh_instance = memnew(MeshInstance3D);
        add_child(mesh_instance);
        mesh_instance->set_owner(this);
        mesh_instance->set_visible(!scene.is_valid());
    }
}


void VFXEditorNode::_ensure_brush_cursor() {
    if (!brush_cursor) {
        brush_cursor = memnew(MeshInstance3D);
        Ref<SphereMesh> sm;
        sm.instantiate();
        sm->set_radius(1.0f);
        sm->set_height(2.0f);
        brush_cursor->set_mesh(sm);

        Ref<StandardMaterial3D> mat;
        mat.instantiate();
        mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
        mat->set_albedo(Color(0.2f, 0.8f, 1.0f, 0.3f));
        mat->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
        mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
        brush_cursor->set_material_override(mat);
        brush_cursor->set_visible(false);

        add_child(brush_cursor);
        brush_cursor->set_owner(this);
    }
}

void VFXEditorNode::_ensure_gizmo_node() {
    if (!gizmo_node) {
        gizmo_node = memnew(MeshInstance3D);
        gizmo_node->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        gizmo_node->set_visible(false);
        add_child(gizmo_node);
        gizmo_node->set_owner(this);
    }
}

void VFXEditorNode::_ensure_origin_indicator() {
    if (!origin_indicator) {
        origin_indicator = memnew(MeshInstance3D);
        Ref<SphereMesh> sm;
        sm.instantiate();
        sm->set_radius(1.0f);
        sm->set_height(2.0f);
        origin_indicator->set_mesh(sm);

        Ref<StandardMaterial3D> mat;
        mat.instantiate();
        mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
        mat->set_albedo(Color(1.0f, 0.5f, 0.0f, 1.0f));
        mat->set_flag(StandardMaterial3D::FLAG_DISABLE_DEPTH_TEST, true);
        origin_indicator->set_material_override(mat);
        origin_indicator->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        origin_indicator->set_visible(false);

        // Keep the pivot marker in the same transform space as scene mesh
        // visuals. Both are children of SceneContainer and are driven from
        // VFXSceneNode global transforms.
        _ensure_scene_container();
        scene_container->add_child(origin_indicator);
        origin_indicator->set_owner(this);
    }
}

void VFXEditorNode::_update_origin_indicator() {
    if (!origin_indicator) return;
    if (active_scene_node.is_valid() && edit_mode == MODE_OBJECT) {
        Vector3 pos = active_scene_node->get_global_transform().get_origin();
        // Match the marker to the same world-space origin used by the
        // corresponding SceneVisual mesh instance.
        origin_indicator->set_global_position(pos);

        if (camera) {
            float dist = camera->get_global_transform().get_origin().distance_to(pos);
            if (dist < 0.001f) dist = 0.001f;
            float vp_h = 1080.0f;
            if (get_viewport()) vp_h = get_viewport()->get_visible_rect().size.y;
            if (vp_h < 1.0f) vp_h = 1.0f;
            float fov = camera->get_fov();
            float fov_rad = Math::deg_to_rad(fov);
            float world_size = dist * tanf(fov_rad * 0.5f) * 2.0f * (6.0f / vp_h);
            origin_indicator->set_scale(Vector3(world_size, world_size, world_size));
        } else {
            origin_indicator->set_scale(Vector3(0.03f, 0.03f, 0.03f));
        }
        origin_indicator->set_visible(true);
    } else {
        origin_indicator->set_visible(false);
    }
}


void VFXEditorNode::_ensure_selection_visual() {
    if (!selection_visual) {
        selection_visual = memnew(MeshInstance3D);
        selection_visual->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        add_child(selection_visual);
        selection_visual->set_owner(this);
    }
}

void VFXEditorNode::_ensure_skeleton_visual() {
    if (!skel_visual) {
        skel_visual = memnew(MeshInstance3D);
        skel_visual->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
        add_child(skel_visual);
        skel_visual->set_owner(this);
    }
}

void VFXEditorNode::_ensure_scene_container() {
    if (!scene_container) {
        scene_container = memnew(Node3D);
        scene_container->set_name("SceneContainer");
        add_child(scene_container);
        scene_container->set_owner(this);
    }
}

// ============================================================================
// SCENE TREE INTEGRATION
// ============================================================================

void VFXEditorNode::mark_scene_dirty() {
    scene_visuals_dirty = true;
}

// ============================================================================
// GIZMO VISUAL TRANSFORM
// ============================================================================
Transform3D VFXEditorNode::_get_visual_gizmo_transform() const {
    Transform3D visual = gizmo_transform;
    if (edit_mode != MODE_OBJECT && active_scene_node.is_valid()) {
        visual = _get_active_mesh_transform() * visual;
    }
    if (edit_mode == MODE_OBJECT && active_scene_node.is_valid() && !gizmo_local) {
        visual.set_basis(Transform3D().get_basis());
    } else {
        Basis b = visual.get_basis();
        b.set_column(0, b.get_column(0).normalized());
        b.set_column(1, b.get_column(1).normalized());
        b.set_column(2, b.get_column(2).normalized());
        visual.set_basis(b);
    }
    return visual;
}

void VFXEditorNode::_update_gizmo_scale() {
    if (!camera) return;

    Vector3 gizmo_pos = gizmo_transform.get_origin();
    if (edit_mode != MODE_OBJECT && active_scene_node.is_valid()) {
        gizmo_pos = _get_active_mesh_transform().xform(gizmo_pos);
    }

    Vector3 cam_pos = camera->get_global_transform().get_origin();
    float dist = (gizmo_pos - cam_pos).length();
    if (dist < 0.001f) dist = 0.001f;

    float vp_h = 1080.0f;
    if (get_viewport()) {
        vp_h = get_viewport()->get_visible_rect().size.y;
    }
    if (vp_h < 1.0f) vp_h = 1.0f;

    float fov = camera->get_fov();
    float fov_rad = Math::deg_to_rad(fov);
    float target_px = 80.0f;
    float world_size = dist * tanf(fov_rad * 0.5f) * 2.0f * (target_px / vp_h);

    world_size = vfx::clampf(world_size, gizmo_min_size, gizmo_max_size);

    if (fabs(world_size - gizmo_screen_scale) > 0.001f) {
        gizmo_screen_scale = world_size;
        if (gizmo_node && gizmo_node->is_visible()) {
            _build_gizmo_mesh();
            gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        }
    } else {
        gizmo_screen_scale = world_size;
    }
}



// ============================================================================
// GIZMO VISIBILITY
// ============================================================================
void VFXEditorNode::_update_gizmo_visibility() {
    if (!gizmo_node) return;
    bool has_mesh_selection = selected_vertex >= 0 || selected_edge >= 0 || selected_face >= 0 ||
                              !selected_vertices.empty() || !selected_edges.empty() || !selected_faces.empty();
    // Object gizmos belong to scene nodes, not just mesh nodes. Empty,
    // transform-only and armature parents must expose the same object gizmo.
    bool has_object_target = (edit_mode == MODE_OBJECT && active_scene_node.is_valid());
    bool show = !gizmo_locked && (has_object_target || has_mesh_selection || selected_bone >= 0);
    if (show && has_object_target) {
        gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        // Rebuild here because selection can change from a mesh node to an
        // empty node without changing edit mode or the gizmo mode.
        _build_gizmo_mesh();
    }
    gizmo_node->set_visible(show);
}



// ============================================================================
// MESH / SKELETON / SKIN / ANIMATOR
// ============================================================================
void VFXEditorNode::set_vfx_mesh(const Ref<VFXMesh>& p_mesh) {
    mesh = p_mesh;
    if (skin.is_valid()) skin->set_mesh(mesh);
    if (painter.is_valid()) painter->set_mesh(mesh);
    if (auto_update) _update_godot_mesh();
}

Ref<VFXMesh> VFXEditorNode::get_vfx_mesh() const { return mesh; }

void VFXEditorNode::refresh_mesh() {
    _update_godot_mesh();
}

void VFXEditorNode::set_vfx_skeleton(const Ref<VFXSkeleton>& p_sk) {
    skeleton = p_sk;
    // A null active skeleton means the selected object has no skeleton; it
    // must not detach the skeleton currently being animated.
    if (p_sk.is_valid()) playback_skeleton = p_sk;
    if (skin.is_valid()) skin->set_skeleton(skeleton);
}

Ref<VFXSkeleton> VFXEditorNode::get_vfx_skeleton() const { return skeleton; }

void VFXEditorNode::create_mixamo_skeleton() {
    Ref<VFXSkeleton> sk;
    sk.instantiate();
    sk->create_mixamo_skeleton();
    set_vfx_skeleton(sk);
}

void VFXEditorNode::set_vfx_skin(const Ref<VFXSkin>& p_skin) {
    skin = p_skin;
    if (skin.is_null()) return;
    if (mesh.is_valid()) skin->set_mesh(mesh);
    if (skeleton.is_valid()) skin->set_skeleton(skeleton);
    skin->set_mesh_transform(get_global_transform());
}

Ref<VFXSkin> VFXEditorNode::get_vfx_skin() const { return skin; }

void VFXEditorNode::auto_weight() {
    if (skin.is_null()) {
        skin.instantiate();
        skin->set_mesh(mesh);
        skin->set_skeleton(skeleton);
    }
    skin->auto_weight_from_bones(4);
    if (auto_update) _update_godot_mesh();
}

void VFXEditorNode::set_vfx_animator(const Ref<VFXAnimator>& p_anim) {
    animator = p_anim;
    // Only a real animator assignment changes playback ownership. Passing null
    // is commonly part of selection cleanup and must not stop playback.
    if (p_anim.is_valid()) playback_animator = p_anim;
}

Ref<VFXAnimator> VFXEditorNode::get_vfx_animator() const { return playback_animator; }

void VFXEditorNode::clear_vfx_animation_context() {
    animator.unref();
    playback_animator.unref();
    playback_skeleton.unref();
}

void VFXEditorNode::set_animator_auto_apply(bool p_enable) { animator_auto_apply = p_enable; }
bool VFXEditorNode::get_animator_auto_apply() const { return animator_auto_apply; }

void VFXEditorNode::apply_animation_frame() {
    const Ref<VFXAnimator>& anim = playback_animator;
    const Ref<VFXSkeleton>& anim_skeleton = playback_skeleton;
    if (anim.is_null()) return;
    int clip = anim->get_current_clip();
    if (clip < 0) return;
    float t = anim->get_playback_time();
    int curve_count = anim->get_curve_count(clip);
    bool skel_changed = false;

    for (int c = 0; c < curve_count; c++) {
        int kind = anim->get_curve_kind(clip, c);
        if (kind == VFXAnimator::CURVE_SCALAR) continue;

        int bone = anim->get_curve_bone_id(clip, c);
        int node_id = anim->get_curve_node_id(clip, c);

        if (bone >= 0) {
            if (anim_skeleton.is_null() || bone >= anim_skeleton->get_bone_count()) continue;
            if (kind == VFXAnimator::CURVE_ROTATION) {
                anim_skeleton->set_bone_local_rotation(bone, anim->sample_quaternion(clip, c, t));
            } else if (kind == VFXAnimator::CURVE_SCALE) {
                anim_skeleton->set_bone_local_scale(bone, anim->sample_vector(clip, c, t));
            } else {
                anim_skeleton->set_bone_local_position(bone, anim->sample_vector(clip, c, t));
            }
            skel_changed = true;
        } else if (node_id >= 0) {
            if (scene.is_null() || scene->get_root().is_null()) continue;
            Ref<VFXSceneNode> node = scene->get_root()->find_node_by_id(node_id);
            if (node.is_null()) continue;
            if (kind == VFXAnimator::CURVE_ROTATION) {
                node->set_local_rotation(anim->sample_quaternion(clip, c, t));
            } else if (kind == VFXAnimator::CURVE_SCALE) {
                node->set_local_scale(anim->sample_vector(clip, c, t));
            } else {
                node->set_local_position(anim->sample_vector(clip, c, t));
            }
            mark_scene_dirty();
        }
    }

    if (skel_changed) {
        anim_skeleton->update_transforms();
        if (scene.is_valid()) {
            // Only the visual(s) driven by this skeleton need new vertex data.
            // Do not call refresh_mesh() here: it rebuilds the hidden direct-mode
            // mesh, and a full scene sync would rebuild every unrelated object.
            animation_visuals_dirty = true;
        } else {
            refresh_mesh();
        }
        if (show_skeleton) _build_skeleton_mesh();
    }
}

// ============================================================================
// VISIBILITY / STATE
// ============================================================================
void VFXEditorNode::set_show_skeleton(bool show) {
    show_skeleton = show;
    if (skel_visual) {
        skel_visual->set_visible(show_skeleton && skeleton.is_valid() && skeleton->get_bone_count() > 0);
    }
    if (show_skeleton && skeleton.is_valid()) {
        _build_skeleton_mesh();
    }
    _update_gizmo_visibility();
}
bool VFXEditorNode::get_show_skeleton() const { return show_skeleton; }
void VFXEditorNode::set_show_weights(bool show) { show_weights = show; if (auto_update) _update_godot_mesh(); }
bool VFXEditorNode::get_show_weights() const { return show_weights; }
void VFXEditorNode::set_visualize_bone(int idx) { visualize_bone = idx; if (show_weights && auto_update) _update_godot_mesh(); }
int VFXEditorNode::get_visualize_bone() const { return visualize_bone; }
void VFXEditorNode::set_auto_update(bool auto_up) { auto_update = auto_up; }
bool VFXEditorNode::get_auto_update() const { return auto_update; }

void VFXEditorNode::set_edit_mode(int mode) {
    edit_mode = mode;
    clear_selection();
    _build_selection_mesh();
    _update_proportional_cursor();
        _update_gizmo_visibility();
}

int VFXEditorNode::get_edit_mode() const { return edit_mode; }

void VFXEditorNode::set_show_wireframe(bool show) {
    show_wireframe = show;
    if (!show_wireframe && selection_visual) selection_visual->set_visible(false);
}

bool VFXEditorNode::get_show_wireframe() const { return show_wireframe; }

void VFXEditorNode::set_viewport_shading_mode(int mode) {
    viewport_shading_mode = CLAMP(mode, VIEWPORT_SHADING_SOLID, VIEWPORT_SHADING_CUSTOM_GDSHADER);
    if (auto_update) {
        _sync_scene_visuals();
    }
}

int VFXEditorNode::get_viewport_shading_mode() const {
    return viewport_shading_mode;
}

void VFXEditorNode::set_viewport_custom_shader(const Ref<Shader>& shader) {
    viewport_custom_shader = shader;
    if (viewport_custom_shader_material.is_null()) {
        viewport_custom_shader_material.instantiate();
    }
    viewport_custom_shader_material->set_shader(viewport_custom_shader);
    if (auto_update && viewport_shading_mode == VIEWPORT_SHADING_CUSTOM_GDSHADER) {
        _sync_scene_visuals();
    }
}

Ref<Shader> VFXEditorNode::get_viewport_custom_shader() const {
    return viewport_custom_shader;
}

void VFXEditorNode::deselect_all() {
    clear_selection();
    _update_gizmo_visibility();
}

void VFXEditorNode::select_all() {
    if (edit_mode == MODE_OBJECT) {
        if (scene.is_valid()) {
            Array nodes = scene->get_all_mesh_nodes();
            set_scene_nodes_selected(nodes);
        }
        return;
    }

    if (!mesh.is_valid()) return;
    selected_faces.clear();
    selected_edges.clear();
    selected_vertices.clear();
    selected_face = selected_edge = selected_vertex = -1;
    selected_bone = -1;

    if (edit_mode == MODE_VERTEX) {
        for (auto *v : mesh->get_vertices()) {
            if (v && !v->deleted) {
                selected_vertices.insert((int)v->id);
                selected_vertex = (int)v->id;
            }
        }
    } else if (edit_mode == MODE_EDGE) {
        for (auto *e : mesh->get_edges()) {
            if (e && !e->deleted) {
                selected_edges.insert((int)e->id);
                selected_edge = (int)e->id;
            }
        }
    } else if (edit_mode == MODE_FACE) {
        for (auto *f : mesh->get_faces()) {
            if (f && !f->deleted) {
                selected_faces.insert((int)f->id);
                selected_face = (int)f->id;
            }
        }
    }
    last_loop_type = 0;
    _update_gizmo_for_selection();
    if (selection_visual) _build_selection_mesh();
    _update_gizmo_visibility();
}

void VFXEditorNode::invert_selection() {
    if (edit_mode == MODE_OBJECT) {
        if (!scene.is_valid()) return;
        Array all_nodes = scene->get_all_mesh_nodes();
        Array inverted;
        for (int i = 0; i < all_nodes.size(); ++i) {
            Ref<VFXSceneNode> node = all_nodes[i];
            if (node.is_valid() && !is_scene_node_selected(node)) inverted.append(node);
        }
        set_scene_nodes_selected(inverted);
        return;
    }

    if (!mesh.is_valid()) return;
    if (edit_mode == MODE_VERTEX) {
        std::unordered_set<int> next;
        for (auto *v : mesh->get_vertices()) if (v && !v->deleted) {
            int id = (int)v->id;
            if (selected_vertices.find(id) == selected_vertices.end()) next.insert(id);
        }
        selected_vertices.swap(next);
        selected_vertex = selected_vertices.empty() ? -1 : *selected_vertices.begin();
    } else if (edit_mode == MODE_EDGE) {
        std::unordered_set<int> next;
        for (auto *e : mesh->get_edges()) if (e && !e->deleted) {
            int id = (int)e->id;
            if (selected_edges.find(id) == selected_edges.end()) next.insert(id);
        }
        selected_edges.swap(next);
        selected_edge = selected_edges.empty() ? -1 : *selected_edges.begin();
    } else if (edit_mode == MODE_FACE) {
        std::unordered_set<int> next;
        for (auto *f : mesh->get_faces()) if (f && !f->deleted) {
            int id = (int)f->id;
            if (selected_faces.find(id) == selected_faces.end()) next.insert(id);
        }
        selected_faces.swap(next);
        selected_face = selected_faces.empty() ? -1 : *selected_faces.begin();
    }
    last_loop_type = 0;
    _update_gizmo_for_selection();
    if (selection_visual) _build_selection_mesh();
    _update_gizmo_visibility();
}

void VFXEditorNode::clear_selection() {
    selected_faces.clear();
    selected_edges.clear();
    selected_vertices.clear();
    selected_face = -1;
    selected_edge = -1;
    selected_vertex = -1;
    selected_bone = -1;
    last_loop_type = 0;
    selected_scene_nodes.clear();
    _update_gizmo_for_selection();
    if (selection_visual) _build_selection_mesh();
    _build_skeleton_mesh();
        _update_gizmo_visibility();
}

int VFXEditorNode::get_selected_face() const { return selected_face; }
int VFXEditorNode::get_selected_edge() const { return selected_edge; }
int VFXEditorNode::get_selected_vertex() const { return selected_vertex; }

// ============================================================================
// SELECTION MODE
// ============================================================================
void VFXEditorNode::set_selection_mode(int mode) {
    if (mode < SELECTION_MODE_SINGLE || mode > SELECTION_MODE_LOOP) return;
    selection_mode = mode;
}

int VFXEditorNode::get_selection_mode() const {
    return selection_mode;
}

bool VFXEditorNode::is_face_selected(int idx) const {
    return selected_faces.find(idx) != selected_faces.end();
}

bool VFXEditorNode::is_edge_selected(int idx) const {
    return selected_edges.find(idx) != selected_edges.end();
}

bool VFXEditorNode::is_vertex_selected(int idx) const {
    return selected_vertices.find(idx) != selected_vertices.end();
}

PackedInt32Array VFXEditorNode::get_selected_faces() const {
    PackedInt32Array arr;
    for (int f : selected_faces) arr.push_back(f);
    return arr;
}

PackedInt32Array VFXEditorNode::get_selected_edges() const {
    PackedInt32Array arr;
    for (int e : selected_edges) arr.push_back(e);
    return arr;
}

PackedInt32Array VFXEditorNode::get_selected_vertices() const {
    PackedInt32Array arr;
    for (int v : selected_vertices) arr.push_back(v);
    return arr;
}

void VFXEditorNode::_handle_element_selection(int hit) {
    switch (edit_mode) {
        case MODE_VERTEX: _handle_vertex_selection(hit); break;
        case MODE_EDGE:   _handle_edge_selection(hit);   break;
        case MODE_FACE:   _handle_face_selection(hit);   break;
    }
}

void VFXEditorNode::_handle_vertex_selection(int hit) {
    switch (selection_mode) {
        case SELECTION_MODE_SINGLE:
            clear_selection();
            selected_vertices.insert(hit);
            selected_vertex = hit;
            break;
        case SELECTION_MODE_MULTI:
            if (selected_vertices.find(hit) != selected_vertices.end()) {
                selected_vertices.erase(hit);
                if (selected_vertex == hit) selected_vertex = -1;
            } else {
                selected_vertices.insert(hit);
                selected_vertex = hit;
            }
            break;
        case SELECTION_MODE_LOOP:
            clear_selection();
            if (mesh.is_valid()) {
                PackedInt32Array loop = mesh->get_vertex_loop(hit);
                for (int i = 0; i < loop.size(); i++) selected_vertices.insert(loop[i]);
            } else {
                selected_vertices.insert(hit);
            }
            selected_vertex = hit;
            break;
    }
}

void VFXEditorNode::_handle_edge_selection(int hit) {
    switch (selection_mode) {
        case SELECTION_MODE_SINGLE:
            clear_selection();
            selected_edges.insert(hit);
            selected_edge = hit;
            last_loop_type = 0;
            break;
        case SELECTION_MODE_MULTI:
            if (selected_edges.find(hit) != selected_edges.end()) {
                selected_edges.erase(hit);
                if (selected_edge == hit) { selected_edge = -1; last_loop_type = 0; }
            } else {
                selected_edges.insert(hit);
                selected_edge = hit;
            }
            break;
        case SELECTION_MODE_LOOP:
            if (!mesh.is_valid()) {
                clear_selection();
                selected_edges.insert(hit);
                selected_edge = hit;
                last_loop_type = 0;
                return;
            }
            if (selected_edge == hit && last_loop_type != 0) {
                selected_edges.clear();
                if (last_loop_type == 1) {
                    PackedInt32Array ring = mesh->get_edge_ring(hit);
                    for (int i = 0; i < ring.size(); i++) selected_edges.insert(ring[i]);
                    last_loop_type = 2;
                } else {
                    PackedInt32Array loop = mesh->get_edge_loop(hit);
                    for (int i = 0; i < loop.size(); i++) selected_edges.insert(loop[i]);
                    last_loop_type = 1;
                }
            } else {
                clear_selection();
                PackedInt32Array loop = mesh->get_edge_loop(hit);
                for (int i = 0; i < loop.size(); i++) selected_edges.insert(loop[i]);
                selected_edge = hit;
                last_loop_type = 1;
            }
            break;
    }
}

void VFXEditorNode::_handle_face_selection(int hit) {
    switch (selection_mode) {
        case SELECTION_MODE_SINGLE:
            clear_selection();
            selected_faces.insert(hit);
            selected_face = hit;
            break;
        case SELECTION_MODE_MULTI:
            if (selected_faces.find(hit) != selected_faces.end()) {
                selected_faces.erase(hit);
                if (selected_face == hit) selected_face = -1;
            } else {
                selected_faces.insert(hit);
                selected_face = hit;
            }
            break;
        case SELECTION_MODE_LOOP:
            clear_selection();
            if (mesh.is_valid()) {
                PackedInt32Array loop = mesh->get_face_loop(hit);
                for (int i = 0; i < loop.size(); i++) selected_faces.insert(loop[i]);
            } else {
                selected_faces.insert(hit);
            }
            selected_face = hit;
            break;
    }
}

// ============================================================================
// BRUSH CURSOR
// ============================================================================
void VFXEditorNode::set_brush_cursor(const Vector3& world_pos, float radius) {
    _ensure_brush_cursor();
    if (brush_cursor) {
        brush_cursor->set_visible(true);
        brush_cursor->set_position(world_pos);
        brush_cursor->set_scale(Vector3(radius, radius, radius));
    }
}

void VFXEditorNode::clear_brush_cursor() {
    if (brush_cursor) brush_cursor->set_visible(false);
}

Variant VFXEditorNode::raycast_mesh(const Vector3& ray_origin, const Vector3& ray_dir, float max_dist) {
    if (mesh.is_null()) return Variant();
    Transform3D inv = get_global_transform().affine_inverse();
    Vector3 local_origin = inv.xform(ray_origin);
    Vector3 local_dir = inv.basis.xform(ray_dir).normalized();
    Vector3 hit;
    if (mesh->raycast(local_origin, local_dir, hit, max_dist)) {
        return hit;
    }
    return Variant();
}

// ============================================================================
// CAMERA
// ============================================================================
void VFXEditorNode::set_camera(Camera3D* p_camera) { camera = p_camera; }
Camera3D* VFXEditorNode::get_camera() const { return camera; }

void VFXEditorNode::set_select_pixel_tolerance(float px) { select_pixel_tolerance = MAX(px, 4.0f); }
float VFXEditorNode::get_select_pixel_tolerance() const { return select_pixel_tolerance; }

void VFXEditorNode::set_gizmo_select_pixel_tolerance(float px) { gizmo_select_pixel_tolerance = MAX(px, 2.0f); }
float VFXEditorNode::get_gizmo_select_pixel_tolerance() const { return gizmo_select_pixel_tolerance; }

void VFXEditorNode::set_proportional_editing_enabled(bool enabled) {
    proportional_editing = enabled;
    _update_proportional_cursor();
}
bool VFXEditorNode::get_proportional_editing_enabled() const { return proportional_editing; }

void VFXEditorNode::set_proportional_radius(float radius) {
    proportional_radius = MAX(radius, 0.001f);
    _update_proportional_cursor();
}
float VFXEditorNode::get_proportional_radius() const { return proportional_radius; }

void VFXEditorNode::set_falloff_mode(int mode) {
    if (mode >= FALLOFF_SMOOTH && mode <= FALLOFF_RANDOM) falloff_mode = mode;
}
int VFXEditorNode::get_falloff_mode() const { return falloff_mode; }

// ============================================================================
// GIZMO â€” SIMPLE ACCESSORS
// ============================================================================
void VFXEditorNode::set_gizmo_mode(int mode) {
    gizmo_mode = mode;
    if (selected_bone >= 0 && skeleton.is_valid()) {
        gizmo_transform = _get_bone_gizmo_transform(selected_bone);
        if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
    }
    gizmo_hover_axis = GIZMO_NONE;
    if (gizmo_node && gizmo_node->is_visible()) {
        _build_gizmo_mesh();
                _update_gizmo_visibility();
    }
}

int VFXEditorNode::get_gizmo_mode() const { return gizmo_mode; }

void VFXEditorNode::set_rigging_mode(bool enabled) {
    rigging_mode = enabled;
    if (selected_bone >= 0 && skeleton.is_valid()) {
        gizmo_transform = _get_bone_gizmo_transform(selected_bone);
        if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        _build_gizmo_mesh();
    }
}

bool VFXEditorNode::get_rigging_mode() const { return rigging_mode; }

void VFXEditorNode::set_humanoid_landmark_mode(bool enabled) {
    humanoid_landmark_mode = enabled;
    if (selected_bone >= 0 && skeleton.is_valid()) {
        gizmo_transform = _get_bone_gizmo_transform(selected_bone);
        if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        _build_gizmo_mesh();
    }
}

bool VFXEditorNode::get_humanoid_landmark_mode() const { return humanoid_landmark_mode; }

void VFXEditorNode::set_gizmo_transform(const Transform3D& t) {
    gizmo_transform = t;
    if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
    _update_origin_indicator();
}

Transform3D VFXEditorNode::get_gizmo_transform() const { return gizmo_transform; }

// ============================================================================
// SKELETON â€” SIMPLE ACCESSORS
// ============================================================================
void VFXEditorNode::set_selected_bone(int idx) {
    selected_bone = idx;
    selected_face = -1;
    selected_edge = -1;
    selected_vertex = -1;
    //active_scene_node = Ref<VFXSceneNode>();
    if (selection_visual) _build_selection_mesh();

    _update_gizmo_visibility();
    if (skeleton.is_valid() && idx >= 0) {
        gizmo_transform = _get_bone_gizmo_transform(idx);
        if (gizmo_node) {
            gizmo_node->set_global_transform(_get_visual_gizmo_transform());
            _build_gizmo_mesh();
        }
    } else {
        // Clearing a bone selection must not hide the ordinary object gizmo.
        // Scene-tree selection calls set_selected_bone(-1) after selecting its
        // active node, so visibility must be derived from the remaining
        // object/mesh selection rather than forced off here.
        _update_gizmo_for_selection();
        _update_gizmo_visibility();
    }
    _build_skeleton_mesh();
}

int VFXEditorNode::get_selected_bone() const {
    return selected_bone;
}

void VFXEditorNode::set_bone_shaft_mesh(const Ref<Mesh>& p_mesh) {
    bone_shaft_mesh = p_mesh;
    if (show_skeleton) _build_skeleton_mesh();
}
Ref<Mesh> VFXEditorNode::get_bone_shaft_mesh() const {
    return bone_shaft_mesh;
}
void VFXEditorNode::set_bone_joint_mesh(const Ref<Mesh>& p_mesh) {
    bone_joint_mesh = p_mesh;
    if (show_skeleton) _build_skeleton_mesh();
}
Ref<Mesh> VFXEditorNode::get_bone_joint_mesh() const {
    return bone_joint_mesh;
}

void VFXEditorNode::set_bone_shaft_radius(float p_r) {
    bone_shaft_radius = MAX(p_r, 0.0001f);
    if (show_skeleton) _build_skeleton_mesh();
}
float VFXEditorNode::get_bone_shaft_radius() const {
    return bone_shaft_radius;
}
void VFXEditorNode::set_bone_joint_radius(float p_r) {
    bone_joint_radius = MAX(p_r, 0.0001f);
    if (show_skeleton) _build_skeleton_mesh();
}
float VFXEditorNode::get_bone_joint_radius() const {
    return bone_joint_radius;
}
void VFXEditorNode::set_bone_tip_radius(float p_r) {
    bone_tip_radius = MAX(p_r, 0.0001f);
    if (show_skeleton) _build_skeleton_mesh();
}
float VFXEditorNode::get_bone_tip_radius() const {
    return bone_tip_radius;
}

// ============================================================================
// SYMMETRY
// ============================================================================
void VFXEditorNode::set_symmetry_enabled(bool enabled) { symmetry_enabled = enabled; }
bool VFXEditorNode::get_symmetry_enabled() const { return symmetry_enabled; }
void VFXEditorNode::set_symmetry_axis(int axis) { symmetry_axis = axis; }
int VFXEditorNode::get_symmetry_axis() const { return symmetry_axis; }

// ============================================================================
// SCENE TREE â€” HIGH LEVEL
// ============================================================================
void VFXEditorNode::set_scene(const Ref<VFXScene>& p_scene) {
    scene = p_scene;
    active_scene_node = Ref<VFXSceneNode>();
    _clear_scene_visuals();
    if (scene.is_valid()) {
        _ensure_scene_container();
        // Keep an empty VFXScene genuinely empty. The first real scene node
        // created by the user/importer becomes the root.
        if (mesh_instance) mesh_instance->set_visible(false);
    } else {
        if (mesh_instance) mesh_instance->set_visible(true);
    }
   // if (scene_tree_panel) {
       // scene_tree_panel->set_scene(scene);

    mark_scene_dirty();
}

Ref<VFXScene> VFXEditorNode::get_scene() const { return scene; }

void VFXEditorNode::set_active_scene_node(const Ref<VFXSceneNode>& p_node) {
    active_scene_node = p_node;

    if (active_scene_node.is_null()) {
        clear_selection();
        // Do not leave the previous object's data wired into edit tools after
        // the active scene-tree item is deleted or deselected.
        set_vfx_mesh(Ref<VFXMesh>());
        set_vfx_skeleton(Ref<VFXSkeleton>());
        set_vfx_skin(Ref<VFXSkin>());
        set_vfx_animator(Ref<VFXAnimator>());
        set_gizmo_transform(Transform3D());
        _update_gizmo_visibility();
        _update_origin_indicator();
        _update_scene_visual_transforms();
        mark_scene_dirty();
        emit_signal("mesh_changed", Ref<VFXMesh>());
        return;
    }
    // NEW: armature/empty parents inherit from their subtree
    Ref<VFXSceneNode> src = active_scene_node;
    if (!src->has_mesh() && !src->has_skeleton()) {
        Array desc = src->get_all_descendants();
        for (int i = 0; i < desc.size(); i++) {
            Ref<VFXSceneNode> d = desc[i];
            if (d.is_valid() && (d->has_mesh() || d->has_skeleton())) {
                src = d;
                break;
            }
        }
    }

    // Keep the previous playback skeleton paired with its animator when the
    // newly selected node has no animator of its own. The active editing
    // skeleton below may still change to match the selected node.
    Ref<VFXSkeleton> retained_playback_skeleton = playback_skeleton;

    if (src->has_mesh())      set_vfx_mesh(src->get_mesh());         else set_vfx_mesh(Ref<VFXMesh>());
    if (src->has_skeleton())  set_vfx_skeleton(src->get_skeleton()); else set_vfx_skeleton(Ref<VFXSkeleton>());
    if (src->has_skin())      set_vfx_skin(src->get_skin());         else set_vfx_skin(Ref<VFXSkin>());
    if (src->has_animator())  set_vfx_animator(src->get_animator()); else set_vfx_animator(Ref<VFXAnimator>());

    if (!src->has_animator()) {
        playback_skeleton = retained_playback_skeleton;
    } else if (!src->has_skeleton()) {
        playback_skeleton.unref();
    }

    emit_signal("mesh_changed", src->get_mesh());
    set_gizmo_transform(active_scene_node->get_global_transform());
    if (gizmo_node) _build_gizmo_mesh();
    clear_selection();
    // The active node is always part of the object-mode selection.
    selected_scene_nodes.push_back(active_scene_node);
    _update_gizmo_visibility();
    _update_origin_indicator();
    _update_scene_visual_transforms();
    mark_scene_dirty();
}

// ------------------------------------------------------------------
// OBJECT-MODE MULTI-SELECT
// ------------------------------------------------------------------
bool VFXEditorNode::is_scene_node_selected(const Ref<VFXSceneNode>& p_node) const {
    if (p_node.is_null()) return false;
    for (const Ref<VFXSceneNode>& n : selected_scene_nodes) {
        if (n == p_node) return true;
    }
    return false;
}

void VFXEditorNode::clear_scene_node_selection() {
    clear_selection();   // also clears selected_scene_nodes + gizmo
    _update_gizmo_visibility();
}

Array VFXEditorNode::get_selected_scene_nodes() const {
    Array arr;
    for (const Ref<VFXSceneNode>& n : selected_scene_nodes) {
        if (n.is_valid()) arr.append(n);
    }
    return arr;
}

void VFXEditorNode::set_scene_nodes_selected(const Array& p_nodes) {
    std::vector<Ref<VFXSceneNode>> requested;
    Ref<VFXSceneNode> last;
    for (int i = 0; i < p_nodes.size(); i++) {
        Ref<VFXSceneNode> n = p_nodes[i];
        if (n.is_null()) continue;
        bool dup = false;
        for (const Ref<VFXSceneNode>& r : requested) if (r == n) { dup = true; break; }
        if (!dup) requested.push_back(n);
        last = n;
    }

    if (last.is_null()) {
        set_active_scene_node(Ref<VFXSceneNode>());
        return;
    }

    // set_active_scene_node() wires mesh/skin/skeleton/animator from the node
    // and (via clear_selection) resets the selection to just the active node.
    set_active_scene_node(last);
    for (const Ref<VFXSceneNode>& n : requested) {
        if (n == last || is_scene_node_selected(n)) continue;
        selected_scene_nodes.push_back(n);
    }
    _update_gizmo_for_selection();
    _update_gizmo_visibility();
}





Ref<VFXSceneNode> VFXEditorNode::get_active_scene_node() const { return active_scene_node; }

bool VFXEditorNode::import_model(const String& filepath, const Ref<VFXSceneNode>& parent) {
    if (scene.is_null()) return false;
    bool ok = scene->import_model(filepath, parent);
    if (ok) mark_scene_dirty();
    return ok;
}

Ref<VFXSceneNode> VFXEditorNode::raycast_scene_node(const Vector3& ray_origin, const Vector3& ray_dir) {
    // Bring the rendered instances and pivot marker up to date before picking.
    // The raycast below uses each VFXSceneNode global transform, so this keeps
    // the visible geometry and the hit-test on the same frame of transforms.
    if (scene.is_valid()) {
        _update_scene_visual_transforms();
    }

    float closest = 1e20f;
    Ref<VFXSceneNode> best;

    if (scene.is_valid()) {
        Array nodes = scene->flatten_tree();
        for (int i = 0; i < nodes.size(); i++) {
            Ref<VFXSceneNode> sn = nodes[i];
            if (sn.is_null() || sn->get_node_type() != VFXSceneNode::NODE_MESH) continue;
            if (!sn->is_visible()) continue;

            Ref<VFXMesh> vmesh = sn->get_mesh();
            if (vmesh.is_null()) continue;

            Transform3D global = sn->get_global_transform();
            Transform3D inv = global.affine_inverse();
            Vector3 local_origin = inv.xform(ray_origin);
            Vector3 local_dir = inv.basis.xform(ray_dir).normalized();

            Vector3 hit;
            if (vmesh->raycast(local_origin, local_dir, hit, closest)) {
                float dist = global.xform(hit).distance_to(ray_origin);
                if (dist < closest) {
                    closest = dist;
                    best = sn;
                }
            }
        }
    }

    // Direct-mode fallback: the active mesh may not be wrapped in any
    // scene node (e.g. create_demo_character() works in direct mode).
    // Still report a hit so texture painting / selection keep working.
    if (best.is_null() && mesh.is_valid()) {
        Transform3D gt = active_scene_node.is_valid()
            ? active_scene_node->get_global_transform()
            : get_global_transform();
        Transform3D inv = gt.affine_inverse();
        Vector3 hit;
        if (mesh->raycast(inv.xform(ray_origin),
                          inv.basis.xform(ray_dir).normalized(), hit)) {
            if (active_scene_node.is_valid()) {
                best = active_scene_node;
            } else {
                // Fabricate a lightweight wrapper so script callers get a
                // non-null node with the right mesh and transform.
                // Parentless node: local transform == global transform.
                best.instantiate();
                best->set_node_name("__direct_mesh__");
                best->set_node_type(VFXSceneNode::NODE_MESH);
                best->set_mesh(mesh);
                best->set_transform(gt);
            }
        }
    }
    return best;
}

// ============================================================================
// SCENE VISUALS
// ============================================================================
MeshInstance3D* VFXEditorNode::_get_scene_visual(uint64_t node_id) {
    MeshInstance3D** ptr = scene_visuals.getptr(node_id);
    if (ptr) return *ptr;
    MeshInstance3D* vis = memnew(MeshInstance3D);
    vis->set_name("SceneVisual_" + String::num_int64(node_id));
    scene_container->add_child(vis);
    vis->set_owner(scene_container);
    scene_visuals.insert(node_id, vis);
    return vis;
}

void VFXEditorNode::_clear_scene_visuals() {
    for (auto& pair : scene_visuals) {
        if (pair.value) memdelete(pair.value);
    }
    scene_visuals.clear();
}

Ref<ArrayMesh> VFXEditorNode::_build_array_mesh_for_node(const Ref<VFXMesh>& p_mesh, const Ref<VFXSkeleton>& p_sk, const Ref<VFXSkin>& p_skin, bool p_show_weights, int p_viz_bone) {
    if (p_mesh.is_null()) return Ref<ArrayMesh>();
    Ref<ArrayMesh> am;
    am.instantiate();

    Array arrays;
    arrays.resize(Mesh::ARRAY_MAX);

    PackedVector3Array positions;
    if (p_skin.is_valid() && p_sk.is_valid() && p_sk->get_bone_count() > 0 && !p_show_weights) {
        p_sk->update_transforms();
        p_skin->set_mesh_transform(Transform3D());
        // compute_skinned_positions() reads the SKIN'S OWN mesh/skeleton refs,
        // which set_vfx_skin() re-points behind this node's back (a skin can
        // be shared between nodes). Re-point the skin to THIS node's data for
        // the computation, then restore — otherwise a shared skin renders
        // with the active node's skeleton (garbage/crumpled mesh that looks
        // like the node vanished) or, on a vertex-count mismatch, produces
        // positions that don't line up with p_mesh's index array, so
        // add_surface_from_arrays() fails and the ArrayMesh ends up with
        // ZERO surfaces — and the caller swaps it in, making the node vanish
        // from the viewport.
        Ref<VFXMesh> prev_mesh = p_skin->get_mesh();
        Ref<VFXSkeleton> prev_skel = p_skin->get_skeleton();
        p_skin->set_mesh(p_mesh);
        p_skin->set_skeleton(p_sk);
        PackedVector3Array skinned = p_skin->compute_skinned_positions();
        p_skin->set_mesh(prev_mesh);
        p_skin->set_skeleton(prev_skel);
        if (skinned.size() == p_mesh->get_vertex_count()) {
            positions = skinned;
        } else {
            positions = p_mesh->get_positions();
        }
    } else {
        positions = p_mesh->get_positions();
    }
    arrays[Mesh::ARRAY_VERTEX] = positions;

    PackedVector3Array normals = p_mesh->get_normals();
    for (int i = 0; i < normals.size(); i++) {
        if (normals[i].length_squared() < 0.0001f) normals[i] = Vector3(0, 1, 0);
        else normals[i] = normals[i].normalized();
    }
    arrays[Mesh::ARRAY_NORMAL] = normals;
    arrays[Mesh::ARRAY_TEX_UV] = p_mesh->get_uvs();
    arrays[Mesh::ARRAY_COLOR] = p_mesh->get_colors();
    arrays[Mesh::ARRAY_INDEX] = p_mesh->get_indices();

    if (!p_show_weights && p_skin.is_valid() && p_sk.is_valid() && p_sk->get_bone_count() > 0) {
        // Pre-skinned, no bone attributes needed
    } else {
        int vc = positions.size();
        if (vc > 0) {
            PackedInt32Array bones;
            PackedFloat32Array weights;
            bones.resize(vc * 4);
            weights.resize(vc * 4);
            for (int i = 0; i < vc; i++) {
                int b[4]; float w[4];
                p_mesh->get_vertex_skinning(i, b, w);
                for (int j = 0; j < 4; j++) {
                    bones[i * 4 + j] = b[j];
                    weights[i * 4 + j] = w[j];
                }
            }
            arrays[Mesh::ARRAY_BONES] = bones;
            arrays[Mesh::ARRAY_WEIGHTS] = weights;
        }
    }

    am->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);

    if (p_show_weights && p_skin.is_valid()) {
        if (am->get_surface_count() > 0) {
            PackedColorArray colors = p_skin->get_weight_visualization(p_viz_bone);
            Array a = am->surface_get_arrays(0);
            PackedVector3Array verts = a[Mesh::ARRAY_VERTEX];
            if (colors.size() == verts.size()) {
                a[Mesh::ARRAY_COLOR] = colors;
                am->clear_surfaces();
                am->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, a);
            }
        }
    }
    return am;
}

void VFXEditorNode::_sync_scene_visuals() {
    if (scene.is_null() || !scene_container) return;
    if (!scene->get_root().is_valid()) {
        // Deleting the root empties the scene. Hide every cached viewport mesh
        // instead of returning early and leaving orphaned geometry on screen.
        for (const auto& pair : scene_visuals) {
            if (pair.value) pair.value->set_visible(false);
        }
        return;
    }

    std::unordered_set<uint64_t> used;
    _sync_node_visual_recursive(scene->get_root(), used);

    // Hide visuals for nodes no longer in the tree or that became invisible
    for (const auto& pair : scene_visuals) {
        if (used.find(pair.key) == used.end()) {
            pair.value->set_visible(false);
        }
    }
}

void VFXEditorNode::_update_scene_visual_transforms() {
    if (scene.is_null() || !scene_container) return;
    if (!scene->get_root().is_valid()) return;
    _update_scene_visual_transforms_recursive(scene->get_root());
    // The pivot is a separate MeshInstance3D; refresh it from the same active
    // node transform after every scene-visual synchronization.
    _update_origin_indicator();
}

void VFXEditorNode::_update_scene_visual_transforms_recursive(const Ref<VFXSceneNode>& p_node) {
    if (p_node.is_null() || !p_node->is_visible()) return;

    if (p_node->get_node_type() == VFXSceneNode::NODE_MESH && p_node->has_mesh()) {
        uint64_t id = p_node->get_instance_id();
        MeshInstance3D** ptr = scene_visuals.getptr(id);
        if (ptr) {
            (*ptr)->set_global_transform(p_node->get_global_transform());
        }
    }

    for (int i = 0; i < p_node->get_child_count(); ++i) {
        _update_scene_visual_transforms_recursive(p_node->get_child(i));
    }
}


void VFXEditorNode::_sync_node_visual_recursive(const Ref<VFXSceneNode>& p_node, std::unordered_set<uint64_t>& r_used) {
    if (p_node.is_null() || !p_node->is_visible()) return;

    if (p_node->get_node_type() == VFXSceneNode::NODE_MESH && p_node->has_mesh()) {
        uint64_t id = p_node->get_instance_id();
        r_used.insert(id);

        MeshInstance3D* visual = _get_scene_visual(id);
        visual->set_visible(true);
        visual->set_global_transform(p_node->get_global_transform());

        Ref<VFXMesh> vmesh = p_node->get_mesh();
        Ref<ArrayMesh> am = _build_array_mesh_for_node(vmesh, p_node->get_skeleton(), p_node->get_skin(), show_weights, visualize_bone);
        if (am.is_valid() && am->get_surface_count() > 0) {
            visual->set_mesh(am);
            if (show_weights && p_node->get_skin().is_valid()) {
                visual->set_surface_override_material(0, weight_material);
            } else if (viewport_shading_mode == VIEWPORT_SHADING_CUSTOM_GDSHADER &&
                    viewport_custom_shader_material.is_valid() &&
                    viewport_custom_shader_material->get_shader().is_valid()) {
                // Custom GDShader preview is viewport-only; it does not overwrite
                // the source mesh material used by export.
                visual->set_surface_override_material(0, viewport_custom_shader_material);
            } else if (viewport_shading_mode == VIEWPORT_SHADING_SOLID) {
                // Solid mode deliberately ignores authored materials and textures.
                visual->set_surface_override_material(0, solid_viewport_material);
            } else {
                Ref<Material> source_material;
                if (p_node->get_paint_material().is_valid()) {
                    // Per-node painted texture/material, set from GDScript.
                    source_material = p_node->get_paint_material();
                } else if (paint_material.is_valid()) {
                    source_material = paint_material;
                } else if (vmesh->material.is_valid()) {
                    source_material = vmesh->material;
                }

                if (source_material.is_valid() &&
                        viewport_shading_mode == VIEWPORT_SHADING_MATERIAL_COLOR) {
                    // Blender-like Material Color: keep the material's base color,
                    // but remove its albedo image so the texture is not displayed.
                    Ref<Resource> duplicated = source_material->duplicate();
                    StandardMaterial3D *standard = duplicated.is_valid()
                            ? Object::cast_to<StandardMaterial3D>(duplicated.ptr())
                            : nullptr;
                    if (standard) {
                        standard->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, Ref<Texture2D>());
                        visual->set_surface_override_material(0, Ref<Material>(standard));
                    } else {
                        // Shader/custom materials cannot be safely reduced to a
                        // simple diffuse color; preserve them rather than breaking them.
                        visual->set_surface_override_material(0, source_material);
                    }
                } else if (source_material.is_valid()) {
                    // Textured mode: preserve the imported or painted material.
                    visual->set_surface_override_material(0, source_material);
                } else {
                    visual->set_surface_override_material(0, base_material);
                }
            }

        }
        // else: build yielded no surface (invalid arrays) — keep whatever mesh
        // the visual already has. NEVER swap in a zero-surface ArrayMesh;
        // that blanks an otherwise healthy node.
    }

    for (int i = 0; i < p_node->get_child_count(); ++i) {
        _sync_node_visual_recursive(p_node->get_child(i), r_used);
    }
}

// Rebuild only scene visuals whose skin is driven by the skeleton currently
// being animated. Static scene objects keep their existing ArrayMesh instances.
void VFXEditorNode::_sync_animated_node_visual_recursive(
        const Ref<VFXSceneNode>& p_node,
        const Ref<VFXSkeleton>& p_skeleton) {
    if (p_node.is_null() || !p_node->is_visible()) return;

    if (p_skeleton.is_valid() &&
            p_node->get_node_type() == VFXSceneNode::NODE_MESH &&
            p_node->has_mesh() &&
            p_node->get_skeleton() == p_skeleton &&
            p_node->get_skin().is_valid()) {
        const uint64_t id = p_node->get_instance_id();
        MeshInstance3D* visual = _get_scene_visual(id);
        Ref<ArrayMesh> updated = _build_array_mesh_for_node(
                p_node->get_mesh(), p_node->get_skeleton(),
                p_node->get_skin(), show_weights, visualize_bone);
        if (updated.is_valid() && updated->get_surface_count() > 0) {
            visual->set_mesh(updated);
            // Preserve the current viewport material override. The animation
            // changes vertex positions, not the node's material assignment.
        }
    }

    for (int i = 0; i < p_node->get_child_count(); ++i) {
        _sync_animated_node_visual_recursive(p_node->get_child(i), p_skeleton);
    }
}

// ============================================================================
// UNIFIED TOUCH API
// ============================================================================
int VFXEditorNode::on_touch_down(const Vector3& ray_origin, const Vector3& ray_dir, const Vector2& screen_pos) {
    // === SCENE MODE (OBJECT-level selection) ===
    if (scene.is_valid() && edit_mode == MODE_OBJECT) {
        bool gizmo_wins = false;
        int gizmo_axis = GIZMO_NONE;
        float gizmo_dist_px = 1e10f;

        if (!gizmo_locked && gizmo_node && gizmo_node->is_visible() && (active_scene_node.is_valid() || selected_bone >= 0)) {
            if (camera && screen_pos.x >= 0.0f)
                gizmo_axis = screen_raycast_gizmo(screen_pos);
            else
                gizmo_axis = raycast_gizmo(ray_origin, ray_dir);

            if (gizmo_axis != GIZMO_NONE)
                gizmo_dist_px = _gizmo_screen_distance(screen_pos, gizmo_axis);
        }

        float bone_dist_px = 1e10f;
        int bone_hit = -1;
        if (show_skeleton && skeleton.is_valid() && skeleton->get_bone_count() > 0) {
            bone_hit = raycast_bone(ray_origin, ray_dir);
            if (bone_hit >= 0)
                bone_dist_px = _bone_screen_distance(screen_pos, bone_hit);
        }

        float best_other = bone_dist_px;
        if (gizmo_axis != GIZMO_NONE) {
            if (best_other >= 1e9f)
                gizmo_wins = true;
            else
                gizmo_wins = (gizmo_dist_px * gizmo_priority) < best_other;
        }

        if (gizmo_wins) {
            gizmo_begin_drag(gizmo_axis, ray_origin, ray_dir);
            return -2;
        }

        // Press didn't grab the gizmo — drop the hover highlight so the
        // axis doesn't stay stuck yellow from the press-time hit test
        if (gizmo_axis != GIZMO_NONE) _clear_gizmo_hover();

        if (bone_hit >= 0) {
            set_selected_bone(bone_hit);
            return bone_hit;
        }

        if (selected_bone < 0) {
            Ref<VFXSceneNode> hit = raycast_scene_node(ray_origin, ray_dir);
            if (hit.is_valid()) {
                // Tapping the already-active, sole-selected node must not
                // re-run the full activation pipeline. set_active_scene_node()
                // rewires mesh/skin/skeleton/animator and rebuilds editor state;
                // doing that for a repeat tap causes a noticeable playback hitch.
                // Keep the multi-select toggle behavior when other nodes are
                // also selected.
                if (hit == active_scene_node && selected_scene_nodes.size() <= 1 &&
                        is_scene_node_selected(hit)) {
                    return SCENE_NODE_HIT;
                }

                // Multi-select (SELECTION_MODE_MULTI): tapping an unselected
                // node adds it to the selection; tapping the active node
                // again removes it (and activates the previous one).
                // Single mode: plain replace, as before.
                std::vector<Ref<VFXSceneNode>> prev = selected_scene_nodes;
                bool already_selected = is_scene_node_selected(hit);

                set_active_scene_node(hit);   // wires mesh/skin/skel + sets {hit}

                if (selection_mode == SELECTION_MODE_MULTI) {
                    if (already_selected && prev.size() > 1) {
                        // Toggle OFF: drop hit, activate the previously-last node.
                        std::vector<Ref<VFXSceneNode>> rest;
                        for (const Ref<VFXSceneNode>& n : prev) {
                            if (n != hit) rest.push_back(n);
                        }
                        Ref<VFXSceneNode> new_active = rest.back();
                        set_active_scene_node(new_active);   // re-wires, resets set
                        for (const Ref<VFXSceneNode>& n : rest) {
                            if (n == new_active || is_scene_node_selected(n)) continue;
                            selected_scene_nodes.push_back(n);
                        }
                    } else {
                        // Toggle ON: restore everything that was selected before.
                        for (const Ref<VFXSceneNode>& n : prev) {
                            if (n == hit || is_scene_node_selected(n)) continue;
                            selected_scene_nodes.push_back(n);
                        }
                    }
                    _update_gizmo_for_selection();
                    _update_gizmo_visibility();
                    _update_origin_indicator();
                }
                return SCENE_NODE_HIT;
            }
            set_active_scene_node(Ref<VFXSceneNode>());
        } else {
            // Empty click while a bone is selected -> deselect it
            clear_selection();
        }
        return -1;
    }

    // === MESH EDIT MODE ===
    if (edit_mode != MODE_OBJECT && mesh.is_valid()) {
        bool has_mesh_selection = selected_vertex >= 0 || selected_edge >= 0 || selected_face >= 0 ||
                                  !selected_vertices.empty() || !selected_edges.empty() || !selected_faces.empty();

        bool gizmo_wins = false;
        int gizmo_axis = GIZMO_NONE;
        float gizmo_dist_px = 1e10f;

        if (!gizmo_locked && has_mesh_selection && gizmo_node && gizmo_node->is_visible()) {
            if (camera && screen_pos.x >= 0.0f)
                gizmo_axis = screen_raycast_gizmo(screen_pos);
            else
                gizmo_axis = raycast_gizmo(ray_origin, ray_dir);

            if (gizmo_axis != GIZMO_NONE)
                gizmo_dist_px = _gizmo_screen_distance(screen_pos, gizmo_axis);
        }

        float mesh_dist_px = 1e10f;
        int mesh_hit = -1;
        int mesh_hit_type = -1;

        if (camera && screen_pos.x >= 0.0f) {
            switch (edit_mode) {
                case MODE_VERTEX: mesh_hit = screen_select_vertex(screen_pos); break;
                case MODE_EDGE:   mesh_hit = screen_select_edge(screen_pos); break;
                case MODE_FACE:   mesh_hit = screen_select_face(screen_pos); break;
            }
            if (mesh_hit >= 0) {
                switch (edit_mode) {
                    case MODE_VERTEX: mesh_dist_px = _vertex_screen_distance(screen_pos, mesh_hit); break;
                    case MODE_EDGE:   mesh_dist_px = _edge_screen_distance(screen_pos, mesh_hit); break;
                    case MODE_FACE:   mesh_dist_px = _face_screen_distance(screen_pos, mesh_hit); break;
                }
            }
        } else {
            mesh_hit = raycast_select(ray_origin, ray_dir);
            if (mesh_hit >= 0) mesh_dist_px = 0.0f; // 3D raycast: treat as "direct hit"
        }

        if (gizmo_axis != GIZMO_NONE) {
            if (mesh_hit < 0)
                gizmo_wins = true;
            else
                gizmo_wins = (gizmo_dist_px * gizmo_priority) < mesh_dist_px;
        }

        if (gizmo_wins) {
            gizmo_begin_drag(gizmo_axis, ray_origin, ray_dir);
            return -2;
        }

        // Press didn't grab the gizmo — drop the hover highlight so the
        // axis doesn't stay stuck yellow from the press-time hit test
        if (gizmo_axis != GIZMO_NONE) _clear_gizmo_hover();

        if (mesh_hit >= 0) {
            _handle_element_selection(mesh_hit);
            _build_selection_mesh();
            _update_gizmo_for_selection();
            _update_gizmo_visibility();
            return MESH_ELEMENT_HIT;
        }

        if (selection_mode == SELECTION_MODE_SINGLE) {
            clear_selection();
        } else {
            if (gizmo_node) gizmo_node->set_visible(false);
        }
        return -1;
    }

    // === SKELETON MODE (fallback when no scene/mesh) ===
    if (show_skeleton) {
        bool gizmo_wins = false;
        int gizmo_axis = GIZMO_NONE;
        float gizmo_dist_px = 1e10f;

        if (!gizmo_locked && skeleton.is_valid() && selected_bone >= 0) {
            if (camera && screen_pos.x >= 0.0f)
                gizmo_axis = screen_raycast_gizmo(screen_pos);
            else
                gizmo_axis = raycast_gizmo(ray_origin, ray_dir);

            if (gizmo_axis != GIZMO_NONE)
                gizmo_dist_px = _gizmo_screen_distance(screen_pos, gizmo_axis);
        }

        float bone_dist_px = 1e10f;
        int bone_hit = -1;
        if (skeleton.is_valid() && skeleton->get_bone_count() > 0) {
            bone_hit = raycast_bone(ray_origin, ray_dir);
            if (bone_hit >= 0)
                bone_dist_px = _bone_screen_distance(screen_pos, bone_hit);
        }

        if (gizmo_axis != GIZMO_NONE) {
            if (bone_hit < 0)
                gizmo_wins = true;
            else
                gizmo_wins = (gizmo_dist_px * gizmo_priority) < bone_dist_px;
        }

        if (gizmo_wins) {
            gizmo_begin_drag(gizmo_axis, ray_origin, ray_dir);
            return -2;
        }

        // Press didn't grab the gizmo — drop the hover highlight so the
        // axis doesn't stay stuck yellow from the press-time hit test
        if (gizmo_axis != GIZMO_NONE) _clear_gizmo_hover();

        if (bone_hit >= 0) {
            set_selected_bone(bone_hit);
            return bone_hit;
        }
        // Empty click -> deselect bone (mirrors mesh-edit mode behavior)
        clear_selection();

    }
    return -1;
}




Dictionary VFXEditorNode::_capture_gizmo_undo_state() const {
    Dictionary state;

    // Mesh edit mode: a native deep copy preserves half-edge topology and
    // editable attributes, not just the rendered ArrayMesh.
    if (edit_mode != MODE_OBJECT && mesh.is_valid()) {
        state["kind"] = "mesh";
        state["label"] = "Transform Mesh Elements";
        state["mesh"] = mesh->duplicate_mesh();
        state["target_node"] = active_scene_node;
        return state;
    }

    // Bone gizmos can affect a connected parent joint and a mirrored bone.
    // Capture every local pose so the complete affected hierarchy is exact.
    if (edit_mode == MODE_OBJECT && selected_bone >= 0 && skeleton.is_valid()) {
        state["kind"] = "skeleton";
        state["label"] = "Transform Bone";
        state["skeleton"] = skeleton;
        Array poses;
        const int count = skeleton->get_bone_count();
        poses.resize(count);
        for (int i = 0; i < count; ++i) {
            Basis basis(skeleton->get_bone_local_rotation(i));
            basis = basis.scaled(skeleton->get_bone_local_scale(i));
            Transform3D pose;
            pose.set_basis(basis);
            pose.set_origin(skeleton->get_bone_local_position(i));
            poses[i] = pose;
        }
        state["poses"] = poses;
        return state;
    }

    // Object mode: capture all selected nodes, including multi-selection.
    if (edit_mode == MODE_OBJECT && active_scene_node.is_valid()) {
        state["kind"] = "objects";
        state["label"] = "Transform Object";
        Array nodes;
        Array transforms;
        if (!selected_scene_nodes.empty()) {
            for (const Ref<VFXSceneNode>& node : selected_scene_nodes) {
                if (node.is_valid()) {
                    nodes.push_back(node);
                    transforms.push_back(node->get_local_transform());
                }
            }
        }
        if (nodes.is_empty()) {
            nodes.push_back(active_scene_node);
            transforms.push_back(active_scene_node->get_local_transform());
        }
        state["nodes"] = nodes;
        state["transforms"] = transforms;
        return state;
    }

    // Fallback for direct/non-scene gizmo contexts.
    state["kind"] = "gizmo";
    state["label"] = "Transform";
    state["transform"] = gizmo_transform;
    return state;
}

void VFXEditorNode::restore_gizmo_undo_state(const Dictionary& state) {
    const String kind = state.get("kind", String());
    UtilityFunctions::print(
    "[UNDO-RESTORE] dictionary size=", state.size(),
    " has_kind=", state.has("kind"),
    " keys=", state.keys()
    );


    if (kind == "mesh") {
        Ref<VFXMesh> snapshot = state.get("mesh", Ref<VFXMesh>());
        Ref<VFXSceneNode> target = state.get("target_node", Ref<VFXSceneNode>());
        if (snapshot.is_null()) return;

        Ref<VFXMesh> restored = snapshot->duplicate_mesh();
        if (target.is_valid()) {
            target->set_mesh(restored);
        }
        set_vfx_mesh(restored);
        _update_godot_mesh();
        _build_selection_mesh();
        _update_gizmo_for_selection();
        if (scene.is_valid()) mark_scene_dirty();
        return;
    }

    if (kind == "skeleton") {
        Ref<VFXSkeleton> target_skeleton = state.get("skeleton", Ref<VFXSkeleton>());
        Array poses = state.get("poses", Array());
        if (target_skeleton.is_null()) return;

        const int count = MIN(target_skeleton->get_bone_count(), poses.size());
        for (int i = 0; i < count; ++i) {
            Transform3D pose = poses[i];
            target_skeleton->set_bone_pose(i, pose);
        }
        target_skeleton->update_transforms();
        if (target_skeleton == skeleton) {
            _build_skeleton_mesh();
            gizmo_transform = _get_bone_gizmo_transform(selected_bone);
            if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
        }
        if (scene.is_valid()) mark_scene_dirty();
        else if (auto_update) _update_godot_mesh();
        return;
    }

    if (kind == "objects") {
        Array nodes = state.get("nodes", Array());
        Array transforms = state.get("transforms", Array());
        UtilityFunctions::print(
            "[UNDO-RESTORE] nodes=", nodes.size(),
            " transforms=", transforms.size()
        );

        const int count = MIN(nodes.size(), transforms.size());
        for (int i = 0; i < count; ++i) {
            Ref<VFXSceneNode> node = nodes[i];
            UtilityFunctions::print(
                "[UNDO-RESTORE] index=", i,
                " valid=", node.is_valid()
            );

            if (node.is_valid()) {
                Transform3D current_transform = node->get_local_transform();
                Transform3D target_transform = transforms[i];
                UtilityFunctions::print(
                    "[UNDO-RESTORE] current=", current_transform.origin,
                    " restoring=", target_transform.origin
                );

                node->set_local_transform(target_transform);
                UtilityFunctions::print(
                    "[UNDO-RESTORE] applied=", node->get_local_transform().origin
                );
            }
        }

        _update_scene_visual_transforms();
        _update_gizmo_for_selection();
        if (scene.is_valid()) mark_scene_dirty();
        UtilityFunctions::print("[UNDO-RESTORE] COMPLETE");
        return;
    }

    if (kind == "gizmo") {
        gizmo_transform = state.get("transform", Transform3D());
        _update_gizmo_for_selection();
        _build_gizmo_mesh();
    }
}

void VFXEditorNode::refresh_scene() {
    mark_scene_dirty();
}

void VFXEditorNode::on_touch_up() {
    if (is_gizmo_dragging()) {
        gizmo_end_drag();
    }
}

void VFXEditorNode::on_touch_drag(const Vector3& ray_origin, const Vector3& ray_dir) {
    if (is_gizmo_dragging()) {
        gizmo_drag(ray_origin, ray_dir);
    }
}


void VFXEditorNode::set_gizmo_local(bool p_local) {
    gizmo_local = p_local;
    _update_gizmo_for_selection();
    _build_gizmo_mesh();
}

bool VFXEditorNode::get_gizmo_local() const {
    return gizmo_local;
}

void VFXEditorNode::set_bone_selection_radius(float radius) {
    bone_selection_radius = MAX(radius, 0.001f);
}
float VFXEditorNode::get_bone_selection_radius() const {
    return bone_selection_radius;
}

void VFXEditorNode::set_gizmo_priority(float p) { gizmo_priority = CLAMP(p, 0.0f, 1.0f); }
float VFXEditorNode::get_gizmo_priority() const { return gizmo_priority; }

void VFXEditorNode::set_gizmo_screen_scale(float scale) {
    gizmo_screen_scale = scale;
    if (gizmo_node) gizmo_node->set_global_transform(_get_visual_gizmo_transform());
}
float VFXEditorNode::get_gizmo_screen_scale() const {
    return gizmo_screen_scale;
}


Transform3D VFXEditorNode::_get_active_mesh_transform() const {
    if (active_scene_node.is_valid()) {
        return active_scene_node->get_global_transform();
    }
    return get_global_transform();
}

Transform3D VFXEditorNode::_get_bone_gizmo_transform(int bone_idx) const {
    if (skeleton.is_null() || bone_idx < 0) return Transform3D();

    Transform3D armature = _get_armature_transform();
    Transform3D bone_local = skeleton->get_bone_model_transform(bone_idx);
    int parent = skeleton->get_bone_parent(bone_idx);

    // In guided Humanoid placement the selected screen landmark is the
    // selected bone's own model-space joint, so the gizmo must sit exactly
    // on that visible point. Normal Rigging mode keeps its shared-parent-joint
    // behavior for individual bone editing.
    Vector3 gizmo_origin;
    if (humanoid_landmark_mode) {
        gizmo_origin = armature.xform(bone_local.get_origin());
    } else {
        // Keep the gizmo at the selected bone's HEAD (the parent joint).
        // Root bones use the armature origin as their head.
        gizmo_origin = (parent < 0)
            ? armature.get_origin()
            : armature.xform(skeleton->get_bone_model_transform(parent).get_origin());
    }

    Transform3D result;
    result.set_origin(gizmo_origin);
    result.basis = armature.basis * bone_local.basis;
    return result;
}

Transform3D VFXEditorNode::_get_armature_transform() const {
    if (scene.is_valid() && skeleton.is_valid()) {
        // Find the node that owns the displayed skeleton, regardless of selection
        Array all = scene->flatten_tree();
        for (int i = 0; i < all.size(); i++) {
            Ref<VFXSceneNode> n = all[i];
            if (n.is_valid() && n->get_skeleton() == skeleton) {
                return n->get_global_transform();
            }
        }
    }
    if (active_scene_node.is_valid() && active_scene_node->has_skeleton()) {
        return active_scene_node->get_global_transform();
    }
    return Transform3D();
}

void VFXEditorNode::set_paint_material(const Ref<Material>& p_mat) {
    paint_material = p_mat;
    _update_godot_mesh();
    mark_scene_dirty();   // ADD: scene visuals pick up / drop paint material
}

Ref<Material> VFXEditorNode::get_paint_material() const { return paint_material; }