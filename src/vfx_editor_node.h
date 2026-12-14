#ifndef VFX_EDITOR_NODE_H
#define VFX_EDITOR_NODE_H

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/curve3d.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <unordered_set>
#include <vector>

#include "vfx_mesh.h"
#include "vfx_skeleton.h"
#include "vfx_skin.h"
#include "vfx_animator.h"
#include "vfx_curve.h"
#include "vfx_texture_painter.h"
#include "vfx_scene.h"
#include "vfx_scene_node.h"

// Forward declare to avoid circular include in header
class VFXSceneTreePanel;

using namespace godot;

class VFXEditorNode : public Node3D {
    GDCLASS(VFXEditorNode, Node3D)

public:
    enum GizmoMode {
        GIZMO_TRANSLATE = 0,
        GIZMO_ROTATE = 1,
        GIZMO_SCALE = 2,
    };

    enum GizmoAxis {
        GIZMO_NONE = -1,
        GIZMO_X = 0,
        GIZMO_Y = 1,
        GIZMO_Z = 2,
        GIZMO_XY = 3,
        GIZMO_XZ = 4,
        GIZMO_YZ = 5,
        GIZMO_XYZ = 6,
        GIZMO_VIEW_ROTATE = 7,
        GIZMO_TRACKBALL = 8,
    };


    enum EditMode {
        MODE_OBJECT = 0,
        MODE_VERTEX = 1,
        MODE_EDGE = 2,
        MODE_FACE = 3,
    };

    enum SelectionMode {
        SELECTION_MODE_SINGLE = 0,
        SELECTION_MODE_MULTI = 1,
        SELECTION_MODE_LOOP = 2,
    };

    // Merge Selected operation modes. Cursor position is supplied in the
    // active mesh's local coordinate space.
    enum MergeMode {
        MERGE_AT_CENTER = 0,
        MERGE_AT_CURSOR = 1,
        MERGE_AT_ACTIVE = 2,
        MERGE_BY_DISTANCE = 3,
    };

    enum FalloffMode {
        FALLOFF_SMOOTH = 0,
        FALLOFF_SPHERE = 1,
        FALLOFF_ROOT = 2,
        FALLOFF_INVERSE_SQUARE = 3,
        FALLOFF_SHARP = 4,
        FALLOFF_LINEAR = 5,
        FALLOFF_CONSTANT = 6,
        FALLOFF_RANDOM = 7,
    };

    enum HitType {
        SCENE_NODE_HIT = -3,
        MESH_ELEMENT_HIT = -5,
    };

protected:
    static void _bind_methods();
    void _notification(int p_what);
    void _emit_mesh_changed();
private:
    // === COMPONENTS ===
    Ref<VFXMesh> mesh;
    Ref<VFXSkeleton> skeleton;
    Ref<VFXSkin> skin;
    // Active editing components may change with selection. Playback references
    // must survive selection clearing and selecting nodes without animation.
    Ref<VFXAnimator> animator;
    Ref<VFXAnimator> playback_animator;
    Ref<VFXSkeleton> playback_skeleton;
    bool animator_auto_apply = true;
    Ref<VFXCurve> active_curve;
    Ref<VFXTexturePainter> painter;
    Ref<Material> paint_material;   // shown on the mesh while texture painting

    Ref<VFXScene> scene;
    Ref<VFXSceneNode> active_scene_node;

    // === OBJECT-MODE MULTI-SELECT ===
    // The active node (last tapped) is always in this list. The gizmo stays
    // anchored to the active node; dragging applies the same world-space
    // delta to every selected node.
    std::vector<Ref<VFXSceneNode>> selected_scene_nodes;
    // World transforms of every selected node captured at gizmo drag start
    // (parallel to selected_scene_nodes); used to move all selected nodes.
    std::vector<Transform3D> object_drag_start_transforms;
    Transform3D object_drag_active_start;

    // === LAST PRIMITIVE (Blender F9-style "adjust last operation") ===
    int last_primitive_type = -1;
    Dictionary last_primitive_params;
    Ref<VFXSceneNode> last_primitive_node;   // scene node if the op went to the scene
    bool last_primitive_target_scene = false;

    // === GODOT NODES ===
    MeshInstance3D* mesh_instance = nullptr;
    MeshInstance3D* brush_cursor = nullptr;
    MeshInstance3D* gizmo_node = nullptr;
    MeshInstance3D* selection_visual = nullptr;
    MeshInstance3D* origin_indicator = nullptr;

    MeshInstance3D* skel_visual = nullptr;
    Node3D* scene_container = nullptr;
    VFXSceneTreePanel* scene_tree_panel = nullptr;
    Camera3D* camera = nullptr;

    // === MATERIALS ===
    Ref<StandardMaterial3D> base_material;
    Ref<StandardMaterial3D> solid_viewport_material;
    Ref<StandardMaterial3D> weight_material;
    Ref<Shader> viewport_custom_shader;
    Ref<ShaderMaterial> viewport_custom_shader_material;
    Ref<Mesh> bone_shaft_mesh;
    Ref<Mesh> bone_joint_mesh;
    float bone_shaft_radius = 0.008f;
    float bone_joint_radius = 0.018f;
    float bone_tip_radius   = 0.012f;


    // === STATE ===
    bool show_skeleton = false;
    bool show_weights = false;
    bool auto_update = true;
    bool show_wireframe = false;
    int viewport_shading_mode = VIEWPORT_SHADING_TEXTURED;
    bool symmetry_enabled = false;
    bool gizmo_locked = false;   // <-- NEW: prevents gizmo from intercepting paint clicks
    int visualize_bone = -1;
    int symmetry_axis = 0; // 0=x, 1=y, 2=z
    int edit_mode = MODE_OBJECT;
    int gizmo_mode = GIZMO_TRANSLATE;
    int gizmo_hover_axis = GIZMO_NONE;
    int selected_bone = -1;
    int selected_face = -1;
    int selected_edge = -1;
    int selected_vertex = -1;
    bool gizmo_local = false;
    bool rigging_mode = false; // enables whole-bone Translate behavior only in Rigging tab
    bool humanoid_landmark_mode = false; // gizmo targets visible guide landmarks, not parent endpoints

    // === SELECTION SETS ===
    std::unordered_set<int> selected_faces;
    std::unordered_set<int> selected_edges;
    std::unordered_set<int> selected_vertices;
    int selection_mode = SELECTION_MODE_SINGLE;
    int last_loop_type = 0; // 0=none, 1=loop, 2=ring
    float select_pixel_tolerance = 8.0f;
    float gizmo_screen_scale = 1.0f;
    float gizmo_select_pixel_tolerance = 12.0f;
    float gizmo_priority = 1.0f;           // 0 = mesh always wins, 1 = gizmo wins when at least as close
    // === GIZMO DRAG STATE ===
    bool gizmo_dragging = false;
    bool gizmo_drag_changed = false;
    Dictionary gizmo_undo_before;
    int gizmo_drag_axis = GIZMO_NONE;
    Vector3 gizmo_drag_start_pos;
    Vector3 gizmo_drag_plane_normal;
    float gizmo_drag_plane_d = 0.0f;
    Transform3D gizmo_transform;
    Transform3D gizmo_drag_start_transform;
    Transform3D gizmo_drag_start_bone_local;   // bone local pose at drag start (absolute deltas)
    Transform3D gizmo_drag_start_bone_parent_local; // parent pose for whole-bone rigging translation
    Quaternion gizmo_drag_start_rotation;
    Vector3 gizmo_drag_start_scale;
    Plane gizmo_drag_plane;
    Vector3 gizmo_drag_start_point;
    Vector3 gizmo_drag_axis_direction;
    float gizmo_drag_axis_start_parameter = 0.0f;
    bool gizmo_drag_axis_parameter_valid = false;
    Vector3 gizmo_drag_initial_vector;   // initial point for rotation drag
    Vector3 gizmo_trackball_previous_vector; // previous sampled point for continuous trackball rotation
    Quaternion gizmo_trackball_accumulated_rotation = Quaternion(0, 0, 0, 1);
    bool gizmo_is_trackball = false;     // <-- NEW
    float gizmo_rotation_angle = 0.0f;   // <-- NEW: accumulated angle for display


    // === MESH EDIT STATE ===
    std::vector<int> mesh_edit_verts;
    std::vector<Vector3> mesh_edit_initial_positions;
    std::vector<float> mesh_edit_weights;
    bool proportional_editing = false;
    float proportional_radius = 1.0f;
    int falloff_mode = FALLOFF_SMOOTH;
    MeshInstance3D* proportional_cursor = nullptr;

    // === SCENE VISUALS ===
    HashMap<uint64_t, MeshInstance3D*> scene_visuals;
    bool scene_visuals_dirty = true;
    bool animation_visuals_dirty = false;

    // === INTERNAL HELPERS ===
    Dictionary _capture_gizmo_undo_state() const;
    void _ensure_mesh_instance();
    void _ensure_brush_cursor();
    void _ensure_gizmo_node();
    void _ensure_selection_visual();
    void _ensure_skeleton_visual();
    void _ensure_scene_container();

    float _vertex_screen_distance(const Vector2& screen_pos, int vidx) const;
    float _edge_screen_distance(const Vector2& screen_pos, int eidx) const;
    float _face_screen_distance(const Vector2& screen_pos, int fidx) const;
    float _gizmo_screen_distance(const Vector2& screen_pos, int axis) const;
    float _bone_screen_distance(const Vector2& screen_pos, int bone_idx) const;

    void _update_godot_mesh();
    void _build_gizmo_mesh();
    void _build_skeleton_mesh();
    void _build_selection_mesh();
    void _append_mesh_surface_transformed(
        PackedVector3Array& r_verts, PackedColorArray& r_cols, PackedInt32Array& r_idx,
        const Ref<Mesh>& p_mesh, const Transform3D& p_transform, const Color& p_tint);
    void _update_gizmo_for_selection();
    void _update_gizmo_visibility();
    Transform3D _get_visual_gizmo_transform() const;
    Transform3D _get_active_mesh_transform() const;
    void _update_gizmo_scale();
    void _ensure_origin_indicator();
    void _update_origin_indicator();

    Transform3D _get_bone_gizmo_transform(int bone_idx) const;


    // Scene tree integration
    //void _on_scene_node_selected(Ref<VFXSceneNode> p_node);
    void mark_scene_dirty();
    // Gizmo pure query (no hover/build side effects)
    int _query_gizmo_screen_hit(const Vector2& screen_pos, float& out_best_dist_sq) const;


    // Scene visuals
    MeshInstance3D* _get_scene_visual(uint64_t node_id);
    void _clear_scene_visuals();
    Ref<ArrayMesh> _build_array_mesh_for_node(const Ref<VFXMesh>& p_mesh, const Ref<VFXSkeleton>& p_sk, const Ref<VFXSkin>& p_skin, bool p_show_weights, int p_viz_bone);
    void _sync_scene_visuals();
    void _sync_node_visual_recursive(const Ref<VFXSceneNode>& p_node, std::unordered_set<uint64_t>& r_used);
    void _sync_animated_node_visual_recursive(const Ref<VFXSceneNode>& p_node, const Ref<VFXSkeleton>& p_skeleton);
    void _update_scene_visual_transforms();
    void _update_scene_visual_transforms_recursive(const Ref<VFXSceneNode>& p_node);
    // Gizmo raycast / drag
    float _ray_plane_intersect(const Vector3& ro, const Vector3& rd, const Vector3& pn, float pd) const;
    float _ray_sphere_intersect(const Vector3& ro, const Vector3& rd, const Vector3& sc, float sr) const;

    // Screen-space selection helpers
    float _point_segment_dist_sq_2d(const Vector2& p, const Vector2& a, const Vector2& b) const;
    bool _point_in_polygon_2d(const Vector2& p, const PackedVector2Array& poly) const;

    // Selection mode internals
    void _handle_element_selection(int hit);
    void _handle_vertex_selection(int hit);
    void _handle_edge_selection(int hit);
    void _handle_face_selection(int hit);
    float _falloff_weight(float t) const;
    void _ensure_proportional_cursor();
    void _update_proportional_cursor();

public:
    VFXEditorNode();
    ~VFXEditorNode();

    // === MESH ===
    void set_vfx_mesh(const Ref<VFXMesh>& p_mesh);
    Ref<VFXMesh> get_vfx_mesh() const;
    void refresh_mesh();

    // === SIGNALS ===
    void emit_mesh_changed(const Ref<VFXMesh>& p_mesh);


    // === SKELETON ===
    void set_vfx_skeleton(const Ref<VFXSkeleton>& p_sk);
    Ref<VFXSkeleton> get_vfx_skeleton() const;
    void create_mixamo_skeleton();

    // === SKIN ===
    void set_vfx_skin(const Ref<VFXSkin>& p_skin);
    Ref<VFXSkin> get_vfx_skin() const;
    void auto_weight();

    // === ANIMATOR ===
    void set_vfx_animator(const Ref<VFXAnimator>& p_anim);
    Ref<VFXAnimator> get_vfx_animator() const;
    // Explicitly discard the retained playback target (e.g. before importing
    // or replacing a scene). Selection changes should not call this.
    void clear_vfx_animation_context();
    // Applies the current clip at the current playback time to the
    // skeleton (bone curves) and scene nodes (node curves). Call after
    // seek()/advance() or let auto-apply handle it during playback.
    void apply_animation_frame();
    void set_animator_auto_apply(bool p_enable);
    bool get_animator_auto_apply() const;

    // === VISIBILITY ===
    void set_show_skeleton(bool show);
    bool get_show_skeleton() const;
    void set_show_weights(bool show);
    bool get_show_weights() const;
    void set_visualize_bone(int idx);
    int get_visualize_bone() const;
    void set_auto_update(bool auto_up);
    bool get_auto_update() const;

    // === BRUSH ===
    void set_brush_cursor(const Vector3& world_pos, float radius);
    void clear_brush_cursor();
    Variant raycast_mesh(const Vector3& ray_origin, const Vector3& ray_dir, float max_dist);

    // === EXPORT ===
    bool export_glb(const String& filepath);
    bool export_glb_animated(const String& filepath, int clip_idx);
    bool export_vat(const String& filepath, int frame_count, float fps);

    // === DEMO ===
    void create_demo_cube();
    void create_demo_character();

    // === PRIMITIVES (Blender-style "Add > Mesh") ===
    // primitive_type: VFXPrimitives::PrimitiveType (Plane, Cube, UV Sphere,
    // Ico Sphere, Cylinder, Cone, Torus, Circle). `params` uses Blender-like
    // keys ("size", "segments", "rings", "subdivisions", "sides", ...).
    void create_primitive(int primitive_type, const Dictionary& params);
    Ref<VFXSceneNode> add_primitive_to_scene(int primitive_type, const Dictionary& params,
                                             const Ref<VFXSceneNode>& parent = Ref<VFXSceneNode>());

    // Blender F9-style "adjust last operation": regenerates the most recent
    // primitive with the given parameters merged over the ones it was
    // created with. No-op if no primitive was created yet.
    void update_last_primitive(const Dictionary& params);
    bool has_last_primitive() const;
    int get_last_primitive_type() const;
    Dictionary get_last_primitive_params() const;

    // === MODELING ===
    void extrude_selected_face(float distance);
    void inset_selected_face(float amount);
    void delete_selected_face();
    void subdivide_selected_face();
    void flip_normals();
    void mesh_cleanup();

    void extrude_selection(float distance);
    void inset_selection(float amount);
    void delete_selection();
    void subdivide_selection();
    void bevel_selection(float amount);
    void knife_selection(const Vector3& p0, const Vector3& p1);
    void merge_selected_vertices(bool at_active = false);
    bool join_selected_objects();
    void merge_selected_geometry(int merge_mode = MERGE_AT_CENTER, float distance = 0.001f,
                                 const Vector3& cursor_position = Vector3());
    void dissolve_selected_edges();
    void select_edge_loop();
    void select_edge_ring();

    // === CURVE ===
    void create_curve_tube(const PackedVector3Array& points, float radius, int segments, int rings);
    void create_curve_ribbon(const PackedVector3Array& points, float width, int segments);
    void set_active_curve(const Ref<VFXCurve>& curve);
    Ref<VFXCurve> get_active_curve() const;
    void curve_to_mesh(float radius, int segments, int rings);

    // === GIZMO ===
    void set_gizmo_mode(int mode);
    void set_rigging_mode(bool enabled);
    bool get_rigging_mode() const;
    void set_humanoid_landmark_mode(bool enabled);
    bool get_humanoid_landmark_mode() const;
    int get_gizmo_mode() const;
    void set_gizmo_transform(const Transform3D& t);
    Transform3D get_gizmo_transform() const;
    Transform3D _get_armature_transform() const;
    int raycast_gizmo(const Vector3& ray_origin, const Vector3& ray_dir);
    void gizmo_begin_drag(int axis, const Vector3& ray_origin, const Vector3& ray_dir);
    void gizmo_drag(const Vector3& ray_origin, const Vector3& ray_dir);
    void gizmo_end_drag();
    bool is_gizmo_dragging() const;
    void set_gizmo_screen_scale(float scale);
    float gizmo_min_size = 0.5f;   // was 0.35f
    float gizmo_max_size = 8.0f;


    float get_gizmo_screen_scale() const;
    void set_gizmo_local(bool p_local);
    bool get_gizmo_local() const;
        void set_bone_shaft_mesh(const Ref<Mesh>& p_mesh);
    Ref<Mesh> get_bone_shaft_mesh() const;
    void set_bone_joint_mesh(const Ref<Mesh>& p_mesh);
    Ref<Mesh> get_bone_joint_mesh() const;
    void set_bone_shaft_radius(float p_r);
    float get_bone_shaft_radius() const;
    void set_bone_joint_radius(float p_r);
    float get_bone_joint_radius() const;
    void set_bone_tip_radius(float p_r);
    float get_bone_tip_radius() const;


    // === GIZMO LOCK (NEW) ===
    void set_gizmo_locked(bool locked);
    bool get_gizmo_locked() const;

    // === BONE ===
    void set_selected_bone(int idx);
    int get_selected_bone() const;
    int raycast_bone(const Vector3& ray_origin, const Vector3& ray_dir) const;

    // === CAMERA ===
    void set_camera(Camera3D* p_camera);
    Camera3D* get_camera() const;
    void set_select_pixel_tolerance(float px);
    float get_select_pixel_tolerance() const;
    void set_gizmo_select_pixel_tolerance(float px);
    float get_gizmo_select_pixel_tolerance() const;
    float bone_selection_radius = 0.05;
    void set_gizmo_priority(float p);
    float get_gizmo_priority() const;

    void set_bone_selection_radius(float radius);
    float get_bone_selection_radius() const;

    // === SCREEN SELECT ===
    int screen_select_vertex(const Vector2& screen_pos);
    int screen_select_edge(const Vector2& screen_pos);
    int screen_select_face(const Vector2& screen_pos);
    PackedInt32Array screen_select_box(const Rect2& screen_rect) const;
    void box_select(const Rect2& screen_rect);
    int screen_raycast_gizmo(const Vector2& screen_pos);
    void _clear_gizmo_hover();

    // === EDIT MODE ===
    void set_edit_mode(int mode);
    int get_edit_mode() const;
    void set_show_wireframe(bool show);
    bool get_show_wireframe() const;

    // Viewport shading: 0 = Solid, 1 = Material Color, 2 = Textured.
    enum ViewportShadingMode {
        VIEWPORT_SHADING_SOLID = 0,
        VIEWPORT_SHADING_MATERIAL_COLOR = 1,
        VIEWPORT_SHADING_TEXTURED = 2,
        VIEWPORT_SHADING_CUSTOM_GDSHADER = 3
    };
    void set_viewport_shading_mode(int mode);
    int get_viewport_shading_mode() const;
    void set_viewport_custom_shader(const Ref<Shader>& shader);
    Ref<Shader> get_viewport_custom_shader() const;

    void clear_selection();
    void select_all();
    void deselect_all();
    void invert_selection();
    int get_selected_face() const;
    int get_selected_edge() const;
    int get_selected_vertex() const;
    int raycast_select(const Vector3& ray_origin, const Vector3& ray_dir);

    // === SELECTION MODE ===
    void set_selection_mode(int mode);
    int get_selection_mode() const;
    bool is_face_selected(int idx) const;
    bool is_edge_selected(int idx) const;
    bool is_vertex_selected(int idx) const;
    PackedInt32Array get_selected_faces() const;
    PackedInt32Array get_selected_edges() const;
    PackedInt32Array get_selected_vertices() const;

    // === PROPORTIONAL EDITING ===
    void set_proportional_editing_enabled(bool enabled);
    bool get_proportional_editing_enabled() const;
    void set_proportional_radius(float radius);
    float get_proportional_radius() const;
    void set_falloff_mode(int mode);
    int get_falloff_mode() const;
    void set_paint_material(const Ref<Material>& p_mat);
    Ref<Material> get_paint_material() const;

    // === TEXTURE PAINTER ===
    void set_texture_painter(const Ref<VFXTexturePainter>& p);
    Ref<VFXTexturePainter> get_texture_painter() const;
    void paint_at(const Vector3& ray_origin, const Vector3& ray_dir);

    // === SYMMETRY ===
    void set_symmetry_enabled(bool enabled);
    bool get_symmetry_enabled() const;
    void set_symmetry_axis(int axis);
    int get_symmetry_axis() const;

    // === SCENE ===
    void set_scene(const Ref<VFXScene>& p_scene);
    Ref<VFXScene> get_scene() const;
    void set_active_scene_node(const Ref<VFXSceneNode>& p_node);
    Ref<VFXSceneNode> get_active_scene_node() const;

    // Object-mode multi-select
    void set_scene_nodes_selected(const Array& p_nodes);   // last element becomes the active node
    Array get_selected_scene_nodes() const;
    void clear_scene_node_selection();
    bool is_scene_node_selected(const Ref<VFXSceneNode>& p_node) const;
    bool import_model(const String& filepath, const Ref<VFXSceneNode>& parent);
    Ref<VFXSceneNode> raycast_scene_node(const Vector3& ray_origin, const Vector3& ray_dir);
    void refresh_scene();


    // === UNIFIED TOUCH ===
    int on_touch_down(const Vector3& ray_origin, const Vector3& ray_dir, const Vector2& screen_pos);
    void on_touch_up();
    void on_touch_drag(const Vector3& ray_origin, const Vector3& ray_dir);
    void restore_gizmo_undo_state(const Dictionary& state);
};

VARIANT_ENUM_CAST(VFXEditorNode::GizmoMode);
VARIANT_ENUM_CAST(VFXEditorNode::GizmoAxis);
VARIANT_ENUM_CAST(VFXEditorNode::EditMode);
VARIANT_ENUM_CAST(VFXEditorNode::SelectionMode);
VARIANT_ENUM_CAST(VFXEditorNode::MergeMode);
VARIANT_ENUM_CAST(VFXEditorNode::FalloffMode);

#endif