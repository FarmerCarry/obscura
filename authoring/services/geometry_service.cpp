/**************************************************************************/
/*  geometry_service.cpp                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "geometry_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"
#include "core/config/engine.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/math/geometry_2d.h"
#include "core/math/random_number_generator.h"
#include "core/os/os.h"
#include "core/templates/local_vector.h"
#include "modules/modules_enabled.gen.h"
#include "scene/2d/light_occluder_2d.h"
#include "scene/2d/mesh_instance_2d.h"
#include "scene/2d/physics/collision_polygon_2d.h"
#include "scene/2d/physics/static_body_2d.h"
#include "scene/2d/polygon_2d.h"
#include "scene/2d/sprite_2d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/multimesh_instance_3d.h"
#include "scene/3d/physics/collision_shape_3d.h"
#include "scene/3d/physics/static_body_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/3d/concave_polygon_shape_3d.h"
#include "scene/resources/3d/convex_polygon_shape_3d.h"
#include "scene/resources/3d/importer_mesh.h"
#include "scene/resources/3d/primitive_meshes.h"
#include "scene/resources/bit_map.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/mesh.h"
#include "scene/resources/multimesh.h"
#include "scene/resources/packed_scene.h"
#include "scene/resources/texture.h"

#ifdef MODULE_CSG_ENABLED
#include "modules/csg/csg_shape.h"
#endif

#include <thirdparty/clipper2/include/clipper2/clipper.h>

#include <algorithm>

namespace geom_svc_detail {

constexpr int CLIPPER_PRECISION = 1;

static Dictionary make_geom_timing_dict(uint64_t p_load_usec, uint64_t p_compute_usec, uint64_t p_save_usec, uint64_t p_total_usec) {
	Dictionary timing;
	timing["load_usec"] = (int64_t)p_load_usec;
	timing["compute_usec"] = (int64_t)p_compute_usec;
	timing["save_usec"] = (int64_t)p_save_usec;
	timing["total_usec"] = (int64_t)p_total_usec;
	return timing;
}

static String to_res_path_safe(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_path.is_empty()) {
		return String();
	}
	if (p_ctx.session) {
		return p_ctx.session->to_res_path(p_path);
	}
	return p_path;
}

static void record_file_write(AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session && !p_path.is_empty()) {
		p_ctx.session->transaction().record_file_mutation(p_path);
		String res_p = p_ctx.session->to_res_path(p_path);
		if (res_p.begins_with("res://")) {
			p_ctx.session->transaction().record_resource_cache_touch(res_p);
		}
	}
}

static void ensure_parent_dir(AuthoringContext &p_ctx, const String &p_res_path) {
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(p_res_path) : p_res_path;
	String parent_dir = abs_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		DirAccess::make_dir_recursive_absolute(parent_dir);
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
	}
}

static void set_owner_recursive(Node *p_node, Node *p_owner) {
	if (!p_node) {
		return;
	}
	if (p_node != p_owner) {
		p_node->set_owner(p_owner);
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		set_owner_recursive(p_node->get_child(i), p_owner);
	}
}

// Manages loading a scene from disk (or session cache), optional temporary SceneTree attachment,
// and clean saving & teardown with zero ObjectDB leaks.
struct ScopedSceneEdit {
	AuthoringContext &ctx;
	String res_path;
	Node *root = nullptr;
	bool owned_by_session = false;
	bool attached_to_tree = false;
	bool prev_editor_hint = false;
	Node::ProcessMode prev_process_mode = Node::PROCESS_MODE_INHERIT;

	explicit ScopedSceneEdit(AuthoringContext &p_ctx) :
			ctx(p_ctx) {}

	~ScopedSceneEdit() {
		detach_from_tree();
		if (root && !owned_by_session) {
			memdelete(root);
			root = nullptr;
		}
	}

	bool load(const String &p_scene_path, AuthoringOpResult &r_err) {
		res_path = to_res_path_safe(ctx, p_scene_path);
		if (res_path.is_empty()) {
			r_err = AuthoringOpResult::failure("INVALID_ARGS", "scene_path", "scene_path must be a non-empty path.");
			return false;
		}
		if (ctx.session && ctx.session->has_open_scene(res_path)) {
			root = ctx.session->get_open_scene(res_path);
			owned_by_session = true;
			if (root) {
				return true;
			}
		}

		String abs_path = ctx.session ? ctx.session->resolve_path(res_path) : res_path;
		if (!FileAccess::exists(res_path) && !FileAccess::exists(abs_path)) {
			r_err = AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Scene file does not exist: %s", res_path));
			return false;
		}

		Ref<PackedScene> packed = ResourceLoader::load(res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (packed.is_null()) {
			r_err = AuthoringOpResult::failure("LOAD_FAILED", res_path, vformat("Failed to load PackedScene: %s", res_path));
			return false;
		}

		root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
		if (!root) {
			r_err = AuthoringOpResult::failure("INSTANTIATE_FAILED", res_path, vformat("Failed to instantiate PackedScene: %s", res_path));
			return false;
		}
		root->set_scene_file_path(res_path);
		owned_by_session = false;
		return true;
	}

	void attach_to_tree() {
		if (!root || root->is_inside_tree()) {
			return;
		}
		SceneTree *st = SceneTree::get_singleton();
		if (!st || !st->get_root()) {
			return;
		}
		prev_editor_hint = Engine::get_singleton()->is_editor_hint();
		prev_process_mode = root->get_process_mode();
		Engine::get_singleton()->set_editor_hint(true);
		root->set_process_mode(Node::PROCESS_MODE_DISABLED);
		st->get_root()->add_child(root);
		attached_to_tree = true;
	}

	void detach_from_tree() {
		if (!attached_to_tree || !root) {
			return;
		}
		if (root->get_parent()) {
			root->get_parent()->remove_child(root);
		}
		root->set_process_mode(prev_process_mode);
		Engine::get_singleton()->set_editor_hint(prev_editor_hint);
		attached_to_tree = false;
	}

	Node *find_node(const String &p_node_path) const {
		if (!root) {
			return nullptr;
		}
		if (p_node_path.is_empty() || p_node_path == "." || p_node_path == "/") {
			return root;
		}
		Node *n = root->get_node_or_null(NodePath(p_node_path));
		if (!n && p_node_path.begins_with("/")) {
			String trimmed = p_node_path.substr(1);
			if (trimmed == String(root->get_name())) {
				return root;
			}
			String prefix = String(root->get_name()) + "/";
			if (trimmed.begins_with(prefix)) {
				n = root->get_node_or_null(NodePath(trimmed.substr(prefix.length())));
			}
		}
		return n;
	}

	Error save() {
		if (!root) {
			return ERR_INVALID_DATA;
		}
		bool was_attached = attached_to_tree;
		if (was_attached) {
			detach_from_tree();
		}

		Ref<PackedScene> out;
		out.instantiate();
		Error err = out->pack(root);
		if (err != OK) {
			return err;
		}

		ensure_parent_dir(ctx, res_path);
		record_file_write(ctx, res_path);
		err = ResourceSaver::save(out, res_path);
		if (err == OK && ctx.session && owned_by_session) {
			ctx.session->mark_scene_dirty(res_path, false);
		}
		return err;
	}
};

// Exact upstream Sprite2DEditor expand() polygon inflation + rect clipping using Clipper2.
static Vector<Vector2> expand_sprite_polygon(const Vector<Vector2> &p_points, const Rect2i &p_rect, float p_epsilon = 2.0f) {
	int size = p_points.size();
	if (size < 2) {
		return Vector<Vector2>();
	}

	Clipper2Lib::PathD subj(p_points.size());
	for (int i = 0; i < p_points.size(); i++) {
		subj[i] = Clipper2Lib::PointD(p_points[i].x, p_points[i].y);
	}

	Clipper2Lib::PathsD solution = Clipper2Lib::InflatePaths({ subj }, p_epsilon, Clipper2Lib::JoinType::Miter, Clipper2Lib::EndType::Polygon, 2.0, CLIPPER_PRECISION, 0.0);
	if (solution.empty()) {
		return p_points;
	}

	Clipper2Lib::RectD clamp(
			p_rect.position.x,
			p_rect.position.y,
			p_rect.position.x + p_rect.size.width,
			p_rect.position.y + p_rect.size.height);
	Clipper2Lib::PathsD out = Clipper2Lib::RectClip(clamp, solution[0], CLIPPER_PRECISION);
	if (out.empty()) {
		return p_points;
	}

	const Clipper2Lib::PathD &p2 = out[0];
	Vector<Vector2> out_points;
	int lasti = (int)p2.size() - 1;
	if (lasti < 0) {
		return p_points;
	}
	Vector2 prev(p2[lasti].x, p2[lasti].y);
	for (size_t i = 0; i < p2.size(); i++) {
		Vector2 cur(p2[i].x, p2[i].y);
		if (cur.distance_to(prev) > 0.5f) {
			out_points.push_back(cur);
			prev = cur;
		}
	}
	return out_points;
}

struct SpriteSilhouetteData {
	Ref<Texture2D> texture;
	Size2 img_size;
	Rect2 rect;
	Vector<Vector<Vector2>> raw_lines;
	Vector<Vector<Vector2>> outline_uvs;
	Vector<Vector<Vector2>> computed_outlines;
	Vector<Vector2> mesh_vertices;
	Vector<Vector2> mesh_uvs;
	Vector<int> mesh_indices;
};

static bool extract_sprite_silhouette(
		Sprite2D *p_sprite,
		const Ref<Texture2D> &p_standalone_texture,
		float p_simplification,
		int p_shrink_pixels,
		int p_grow_pixels,
		float p_alpha_threshold,
		bool p_for_polygon_2d,
		bool p_compute_mesh,
		SpriteSilhouetteData &r_out,
		AuthoringOpResult &r_err) {
	Ref<Texture2D> texture = p_sprite ? p_sprite->get_texture() : p_standalone_texture;
	if (texture.is_null()) {
		r_err = AuthoringOpResult::failure("EMPTY_TEXTURE", p_sprite ? String(p_sprite->get_name()) : "texture_path", "No valid Texture2D found to extract silhouette from.");
		return false;
	}

	Ref<Image> image = texture->get_image();
	if (image.is_null() || image->is_empty()) {
		r_err = AuthoringOpResult::failure("EMPTY_IMAGE", p_sprite ? String(p_sprite->get_name()) : "texture_path", "Texture2D returned an empty Image.");
		return false;
	}
	if (image->is_compressed()) {
		image = image->duplicate();
		image->decompress();
	}

	Rect2 rect;
	if (p_sprite) {
		rect = p_sprite->is_region_enabled() ? p_sprite->get_region_rect() : Rect2(Point2(), image->get_size());
		rect.size /= Vector2(p_sprite->get_hframes(), p_sprite->get_vframes());
		rect.position += p_sprite->get_frame_coords() * rect.size;
	} else {
		rect = Rect2(Point2(), image->get_size());
	}

	Ref<BitMap> bm;
	bm.instantiate();
	bm->create_from_image_alpha(image, p_alpha_threshold);

	if (p_shrink_pixels > 0) {
		bm->shrink_mask(p_shrink_pixels, rect);
	}
	if (p_grow_pixels > 0) {
		bm->grow_mask(p_grow_pixels, rect);
	}

	Vector<Vector<Vector2>> lines = bm->clip_opaque_to_polygons(rect, p_simplification);
	if (lines.is_empty()) {
		r_err = AuthoringOpResult::failure("EMPTY_SILHOUETTE", p_sprite ? String(p_sprite->get_name()) : "texture_path", "Alpha mask produced zero opaque polygons.");
		return false;
	}

	Rect2i local_rect(Point2i(0, 0), Size2i(Math::round(rect.size.x), Math::round(rect.size.y)));
	for (int i = 0; i < lines.size(); i++) {
		lines.write[i] = expand_sprite_polygon(lines[i], local_rect, p_simplification);
	}

	r_out.texture = texture;
	r_out.img_size = image->get_size();
	r_out.rect = rect;
	r_out.raw_lines = lines;

	bool flip_h = p_sprite ? p_sprite->is_flipped_h() : false;
	bool flip_v = p_sprite ? p_sprite->is_flipped_v() : false;
	bool centered = p_sprite ? p_sprite->is_centered() : true;
	Vector2 offset = p_sprite ? p_sprite->get_offset() : Vector2();

	if (p_compute_mesh) {
		for (int j = 0; j < lines.size(); j++) {
			if (lines[j].size() < 3) {
				continue;
			}
			int index_ofs = r_out.mesh_vertices.size();
			for (int i = 0; i < lines[j].size(); i++) {
				Vector2 vtx = lines[j][i];
				r_out.mesh_uvs.push_back((vtx + rect.position) / r_out.img_size);

				if (flip_h) {
					vtx.x = rect.size.x - vtx.x;
				}
				if (flip_v) {
					vtx.y = rect.size.y - vtx.y;
				}
				vtx += offset;
				if (centered) {
					vtx -= rect.size / 2.0f;
				}
				r_out.mesh_vertices.push_back(vtx);
			}

			Vector<int> poly = Geometry2D::triangulate_polygon(lines[j]);
			for (int i = 0; i < poly.size(); i += 3) {
				for (int k = 0; k < 3; k++) {
					r_out.mesh_indices.push_back(poly[i + k] + index_ofs);
				}
			}
		}
	} else {
		for (int pi = 0; pi < lines.size(); pi++) {
			if (lines[pi].size() < 3) {
				continue;
			}
			Vector<Vector2> ol;
			Vector<Vector2> col;
			ol.resize(lines[pi].size());
			col.resize(lines[pi].size());

			for (int i = 0; i < lines[pi].size(); i++) {
				Vector2 vtx = lines[pi][i];
				ol.write[i] = vtx + rect.position;

				if (flip_h) {
					vtx.x = rect.size.x - vtx.x;
				}
				if (flip_v) {
					vtx.y = rect.size.y - vtx.y;
				}
				if (!p_for_polygon_2d) {
					vtx += offset;
				}
				if (centered) {
					vtx -= rect.size / 2.0f;
				}
				col.write[i] = vtx;
			}
			r_out.outline_uvs.push_back(ol);
			r_out.computed_outlines.push_back(col);
		}
	}

	return true;
}

static void add_2d_sibling_or_child(Node *p_scene_root, Node *p_ref_node, Node *p_new_node) {
	if (p_ref_node != p_scene_root && p_ref_node->get_parent()) {
		p_ref_node->get_parent()->add_child(p_new_node, true);
		Node2D *new_2d = Object::cast_to<Node2D>(p_new_node);
		Node2D *ref_2d = Object::cast_to<Node2D>(p_ref_node);
		if (new_2d && ref_2d) {
			new_2d->set_transform(ref_2d->get_transform());
		}
	} else {
		p_ref_node->add_child(p_new_node, true);
	}
	set_owner_recursive(p_new_node, p_scene_root);
}

static Node *replace_node_in_scene(Node *&r_scene_root, Node *p_old_node, Node *p_new_node) {
	String old_name = p_old_node->get_name();
	Node *parent = p_old_node->get_parent();
	int idx = p_old_node->get_index();

	Node2D *old_2d = Object::cast_to<Node2D>(p_old_node);
	Node2D *new_2d = Object::cast_to<Node2D>(p_new_node);
	if (old_2d && new_2d) {
		new_2d->set_transform(old_2d->get_transform());
		new_2d->set_visible(old_2d->is_visible());
		new_2d->set_modulate(old_2d->get_modulate());
		new_2d->set_self_modulate(old_2d->get_self_modulate());
		new_2d->set_z_index(old_2d->get_z_index());
	}

	Vector<Node *> children;
	for (int i = 0; i < p_old_node->get_child_count(); i++) {
		children.push_back(p_old_node->get_child(i));
	}
	for (Node *c : children) {
		p_old_node->remove_child(c);
		p_new_node->add_child(c);
	}

	if (parent) {
		parent->remove_child(p_old_node);
		p_new_node->set_name(old_name);
		parent->add_child(p_new_node);
		parent->move_child(p_new_node, idx);
		set_owner_recursive(p_new_node, r_scene_root);
	} else {
		p_new_node->set_name(old_name);
		p_new_node->set_scene_file_path(p_old_node->get_scene_file_path());
		r_scene_root = p_new_node;
		set_owner_recursive(p_new_node, r_scene_root);
	}
	memdelete(p_old_node);
	return p_new_node;
}

static Ref<Texture2D> load_texture_from_path(const AuthoringContext &p_ctx, const String &p_texture_path) {
	String res_path = to_res_path_safe(p_ctx, p_texture_path);
	Ref<Texture2D> tex = ResourceLoader::load(res_path, "Texture2D");
	if (tex.is_valid()) {
		return tex;
	}
	// Fallback: load raw image file (PNG/JPG/etc.) directly into an ImageTexture.
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(res_path) : res_path;
	Ref<Image> img = Image::load_from_file(abs_path);
	if (img.is_valid() && !img->is_empty()) {
		return ImageTexture::create_from_image(img);
	}
	return Ref<Texture2D>();
}

static AuthoringOpResult create_3d_collisions_for_mesh(
		const Dictionary &p_args,
		AuthoringContext &p_ctx,
		const String &p_mode) {
	const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", "");
	String placement = p_args.get("placement", "static_body_child");
	bool save_scene = p_args.get("save_scene", true);

	const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
	ScopedSceneEdit edit(p_ctx);
	AuthoringOpResult err_res;
	if (!edit.load(scene_path, err_res)) {
		return err_res;
	}

	Node *target_node = edit.find_node(node_path);
	MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(target_node);
	if (!mi) {
		return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("MeshInstance3D not found at path '%s' in '%s'.", node_path, edit.res_path));
	}

	Ref<Mesh> mesh = mi->get_mesh();
	if (mesh.is_null()) {
		return AuthoringOpResult::failure("EMPTY_MESH", node_path, "MeshInstance3D has no Mesh resource assigned.");
	}
	const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

	if (placement == "sibling" && mi == edit.root) {
		return AuthoringOpResult::failure("INVALID_PLACEMENT", node_path, "Cannot create a collision shape as a sibling of the scene root. Use placement='static_body_child'.");
	}

	const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
	Vector<Ref<Shape3D>> shapes;
	String shape_type_name;
	int stat_count = 0;

	if (p_mode == "trimesh") {
		Ref<ConcavePolygonShape3D> s = mesh->create_trimesh_shape();
		if (s.is_null()) {
			return AuthoringOpResult::failure("SHAPE_GENERATION_FAILED", node_path, "Mesh::create_trimesh_shape() returned null.");
		}
		stat_count = s->get_faces().size() / 3;
		shapes.push_back(s);
		shape_type_name = "ConcavePolygonShape3D";
	} else if (p_mode == "convex") {
		bool clean = p_args.get("clean", true);
		bool simplify = p_args.get("simplify", false);
		Ref<ConvexPolygonShape3D> s = mesh->create_convex_shape(clean, simplify);
		if (s.is_null()) {
			return AuthoringOpResult::failure("SHAPE_GENERATION_FAILED", node_path, "Mesh::create_convex_shape() returned null.");
		}
		stat_count = s->get_points().size();
		shapes.push_back(s);
		shape_type_name = "ConvexPolygonShape3D";
	} else if (p_mode == "vhacd") {
		Ref<MeshConvexDecompositionSettings> settings;
		settings.instantiate();
		settings->set_max_convex_hulls((uint32_t)(int)p_args.get("max_convex_hulls", 32));
		settings->set_max_concavity((real_t)(double)p_args.get("max_concavity", 0.001));
		settings->set_resolution((uint32_t)(int)p_args.get("resolution", 10000));
		settings->set_max_num_vertices_per_convex_hull((uint32_t)(int)p_args.get("max_num_vertices_per_convex_hull", 32));
		settings->set_min_volume_per_convex_hull((real_t)(double)p_args.get("min_volume_per_convex_hull", 0.0001));
		settings->set_convex_hull_approximation((bool)p_args.get("convex_hull_approximation", true));
		String decomp_mode = p_args.get("mode", "voxel");
		if (decomp_mode == "tetrahedron") {
			settings->set_mode(MeshConvexDecompositionSettings::CONVEX_DECOMPOSITION_MODE_TETRAHEDRON);
		} else {
			settings->set_mode(MeshConvexDecompositionSettings::CONVEX_DECOMPOSITION_MODE_VOXEL);
		}

		shapes = mesh->convex_decompose(settings);
		if (shapes.is_empty()) {
			return AuthoringOpResult::failure("VHACD_FAILED", node_path, "Mesh::convex_decompose() produced zero convex hulls.");
		}
		stat_count = shapes.size();
		shape_type_name = "ConvexPolygonShape3D";
	}

	Array created_nodes;
	if (placement == "sibling") {
		for (int i = 0; i < shapes.size(); i++) {
			CollisionShape3D *cshape = memnew(CollisionShape3D);
			cshape->set_shape(shapes[i]);
			cshape->set_name("CollisionShape3D");
			cshape->set_transform(mi->get_transform());
			mi->add_sibling(cshape, true);
			cshape->set_owner(edit.root);
			created_nodes.push_back(String(edit.root->get_path_to(cshape)));
		}
	} else {
		StaticBody3D *body = memnew(StaticBody3D);
		String body_name = p_args.get("body_name", "StaticBody3D");
		if (!body_name.is_empty()) {
			body->set_name(body_name);
		}
		mi->add_child(body, true);
		body->set_owner(edit.root);
		created_nodes.push_back(String(edit.root->get_path_to(body)));

		for (int i = 0; i < shapes.size(); i++) {
			CollisionShape3D *cshape = memnew(CollisionShape3D);
			cshape->set_shape(shapes[i]);
			cshape->set_name("CollisionShape3D");
			body->add_child(cshape, true);
			cshape->set_owner(edit.root);
			created_nodes.push_back(String(edit.root->get_path_to(cshape)));
		}
	}
	const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

	uint64_t save_usec = 0;
	if (save_scene) {
		const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
		Error serr = edit.save();
		if (serr != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
		}
		save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
	}

	Dictionary out;
	out["scene_path"] = edit.res_path;
	out["node_path"] = String(edit.root->get_path_to(mi));
	out["shape_type"] = shape_type_name;
	out["shape_count"] = shapes.size();
	out["created_nodes"] = created_nodes;
	if (p_mode == "trimesh") {
		out["face_count"] = stat_count;
	} else if (p_mode == "convex") {
		out["point_count"] = stat_count;
	} else if (p_mode == "vhacd") {
		out["hull_count"] = stat_count;
	}
	out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
	return AuthoringOpResult::success(out);
}

} // namespace geom_svc_detail

Vector<AuthoringCommandSpec> GeometryService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	// 1. geom.sprite_to_polygon
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.sprite_to_polygon";
		s.summary = "Extract alpha silhouette from a Sprite2D or Texture2D and create/update a Polygon2D with UVs and vertices.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path containing the Sprite2D or destination scene.");
		props["node_path"] = string_prop("Path to source Sprite2D node inside the scene.");
		props["texture_path"] = string_prop("Optional standalone Texture2D / image path if no Sprite2D node is referenced.");
		props["target_node_path"] = string_prop("Optional existing Polygon2D node path to update in place.");
		props["replace_sprite"] = boolean_prop("Replace the Sprite2D node with the new Polygon2D (default false).");
		props["output_name"] = string_prop("Optional node name for newly created Polygon2D.");
		props["simplification"] = number_prop("Polygon simplification epsilon in pixels (default 2.0).");
		props["shrink_pixels"] = integer_prop("Mask shrink iterations in pixels (default 0).");
		props["grow_pixels"] = integer_prop("Mask grow iterations in pixels (default 2).");
		props["alpha_threshold"] = number_prop("Alpha threshold in [0, 1] for BitMap mask (default 0.1).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["polygon_count"] = integer_prop();
		res["vertex_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 2. geom.sprite_to_mesh
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.sprite_to_mesh";
		s.summary = "Triangulate a Sprite2D or Texture2D alpha silhouette into an ArrayMesh on a MeshInstance2D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to source Sprite2D node.");
		props["texture_path"] = string_prop("Optional standalone Texture2D / image path.");
		props["replace_sprite"] = boolean_prop("Replace Sprite2D with MeshInstance2D (default false).");
		props["output_name"] = string_prop("Optional node name for created MeshInstance2D.");
		props["output_mesh_path"] = string_prop("Optional res:// path to save generated ArrayMesh resource.");
		props["simplification"] = number_prop("Simplification epsilon in pixels (default 2.0).");
		props["shrink_pixels"] = integer_prop("Mask shrink pixels (default 0).");
		props["grow_pixels"] = integer_prop("Mask grow pixels (default 2).");
		props["alpha_threshold"] = number_prop("Alpha threshold in [0, 1] (default 0.1).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["vertex_count"] = integer_prop();
		res["triangle_count"] = integer_prop();
		res["mesh_path"] = string_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 3. geom.sprite_to_collision
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.sprite_to_collision";
		s.summary = "Generate CollisionPolygon2D node(s) from a Sprite2D alpha silhouette.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to source Sprite2D node.");
		props["parent_node_path"] = string_prop("Optional parent node path (e.g. StaticBody2D) to attach CollisionPolygon2D children.");
		props["create_static_body"] = boolean_prop("Wrap created CollisionPolygon2D nodes inside a new StaticBody2D child (default false).");
		props["simplification"] = number_prop("Simplification epsilon in pixels (default 2.0).");
		props["shrink_pixels"] = integer_prop("Mask shrink pixels (default 0).");
		props["grow_pixels"] = integer_prop("Mask grow pixels (default 2).");
		props["alpha_threshold"] = number_prop("Alpha threshold in [0, 1] (default 0.1).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["created_nodes"] = array_prop(string_prop());
		res["polygon_count"] = integer_prop();
		res["total_vertices"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 4. geom.sprite_to_occluder
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.sprite_to_occluder";
		s.summary = "Generate LightOccluder2D node(s) with OccluderPolygon2D from a Sprite2D alpha silhouette.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to source Sprite2D node.");
		props["simplification"] = number_prop("Simplification epsilon in pixels (default 2.0).");
		props["shrink_pixels"] = integer_prop("Mask shrink pixels (default 0).");
		props["grow_pixels"] = integer_prop("Mask grow pixels (default 2).");
		props["alpha_threshold"] = number_prop("Alpha threshold in [0, 1] (default 0.1).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["created_nodes"] = array_prop(string_prop());
		res["occluder_count"] = integer_prop();
		res["total_vertices"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 5. geom.mesh_create_trimesh_collision
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_create_trimesh_collision";
		s.summary = "Create StaticBody3D + CollisionShape3D (or sibling CollisionShape3D) with ConcavePolygonShape3D from a MeshInstance3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to MeshInstance3D node.");
		Array pl_enum;
		pl_enum.push_back("static_body_child");
		pl_enum.push_back("sibling");
		props["placement"] = string_prop("Collision placement mode (default 'static_body_child').", pl_enum);
		props["body_name"] = string_prop("Optional StaticBody3D node name.");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["shape_type"] = string_prop();
		res["face_count"] = integer_prop();
		res["created_nodes"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 6. geom.mesh_create_convex_collision
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_create_convex_collision";
		s.summary = "Create single clean/simplified ConvexPolygonShape3D collision from a MeshInstance3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to MeshInstance3D node.");
		props["clean"] = boolean_prop("Clean duplicate/interior vertices (default true).");
		props["simplify"] = boolean_prop("Simplify convex hull (default false).");
		Array pl_enum;
		pl_enum.push_back("static_body_child");
		pl_enum.push_back("sibling");
		props["placement"] = string_prop("Collision placement mode (default 'static_body_child').", pl_enum);
		props["body_name"] = string_prop("Optional StaticBody3D node name.");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["shape_type"] = string_prop();
		res["point_count"] = integer_prop();
		res["created_nodes"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 7. geom.mesh_create_vhacd_collisions
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_create_vhacd_collisions";
		s.summary = "Decompose a MeshInstance3D into multiple ConvexPolygonShape3D hulls via VHACD.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to MeshInstance3D node.");
		Array pl_enum;
		pl_enum.push_back("static_body_child");
		pl_enum.push_back("sibling");
		props["placement"] = string_prop("Collision placement mode (default 'static_body_child').", pl_enum);
		props["body_name"] = string_prop("Optional StaticBody3D node name.");
		props["max_convex_hulls"] = integer_prop("Maximum convex hulls (default 32).");
		props["max_concavity"] = number_prop("Maximum concavity tolerance (default 0.001).");
		props["resolution"] = integer_prop("VHACD voxelization resolution (default 10000).");
		props["max_num_vertices_per_convex_hull"] = integer_prop("Max vertices per hull (default 32).");
		props["min_volume_per_convex_hull"] = number_prop("Minimum hull volume (default 0.0001).");
		props["convex_hull_approximation"] = boolean_prop("Enable convex hull approximation (default true).");
		Array mode_enum;
		mode_enum.push_back("voxel");
		mode_enum.push_back("tetrahedron");
		props["mode"] = string_prop("Decomposition mode: voxel or tetrahedron (default 'voxel').", mode_enum);
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["hull_count"] = integer_prop();
		res["created_nodes"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 8. geom.mesh_unwrap_uv2
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_unwrap_uv2";
		s.summary = "Unwrap UV2 lightmap coordinates on an ArrayMesh (via xatlas) or enable add_uv2 on a PrimitiveMesh.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path containing the MeshInstance3D (optional if mesh_path is provided).");
		props["node_path"] = string_prop("Path to MeshInstance3D node inside scene_path.");
		props["mesh_path"] = string_prop("Standalone Mesh resource path to unwrap (optional if scene_path + node_path provided).");
		props["output_mesh_path"] = string_prop("Optional res:// path to save the unwrapped ArrayMesh.");
		props["texel_size"] = number_prop("Lightmap texel size in meters (default 0.05).");
		props["convert_primitive_to_array_mesh"] = boolean_prop("Convert PrimitiveMesh into an xatlas-unwrapped ArrayMesh (default false).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props);
		Dictionary res;
		res["surface_count"] = integer_prop();
		res["uv2_vertex_count"] = integer_prop();
		res["lightmap_size_hint"] = array_prop(integer_prop());
		res["mesh_path"] = string_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 9. geom.mesh_generate_lods
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_generate_lods";
		s.summary = "Generate mesh LOD levels using ImporterMesh::generate_lods (meshoptimizer).";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path containing MeshInstance3D (optional if mesh_path provided).");
		props["node_path"] = string_prop("Path to MeshInstance3D node.");
		props["mesh_path"] = string_prop("Standalone Mesh resource path.");
		props["output_mesh_path"] = string_prop("Optional res:// path to save the resulting ArrayMesh.");
		props["normal_merge_angle"] = number_prop("Normal merge angle in degrees (default 60.0).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props);
		Dictionary res;
		res["surface_count"] = integer_prop();
		res["lod_counts"] = array_prop(integer_prop());
		res["total_lods"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 10. geom.mesh_create_outline
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.mesh_create_outline";
		s.summary = "Create an inverted-hull outline MeshInstance3D child from a MeshInstance3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to source MeshInstance3D node.");
		props["margin"] = number_prop("Outline extrusion margin (default 0.05).");
		props["output_name"] = string_prop("Optional child node name.");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["surface_count"] = integer_prop();
		res["margin"] = number_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 11. geom.multimesh_populate
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.multimesh_populate";
		s.summary = "Area-weighted surface scatter of MultiMeshInstance3D instances onto a target MeshInstance3D surface.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to MultiMeshInstance3D node.");
		props["surface_node_path"] = string_prop("Path to target MeshInstance3D surface node.");
		props["mesh_node_path"] = string_prop("Optional source MeshInstance3D node path.");
		props["mesh_path"] = string_prop("Optional source Mesh resource path.");
		props["amount"] = integer_prop("Number of instances to scatter (default 128).");
		Array axis_enum;
		axis_enum.push_back("x");
		axis_enum.push_back("y");
		axis_enum.push_back("z");
		props["axis"] = string_prop("Mesh up axis (default 'y').", axis_enum);
		props["tilt_random"] = number_prop("Random tilt in [0, 1] (default 0.0).");
		props["rotate_random"] = number_prop("Random rotation in [0, 1] (default 0.0).");
		props["scale_random"] = number_prop("Random scale jitter (default 0.0).");
		props["scale"] = number_prop("Base instance scale (default 1.0).");
		props["seed"] = integer_prop("Optional deterministic RNG seed.");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path", "surface_node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["instance_count"] = integer_prop();
		res["surface_face_count"] = integer_prop();
		res["total_surface_area"] = number_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 12. geom.csg_bake_mesh
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.csg_bake_mesh";
		s.summary = "Update and bake a CSGShape3D root hierarchy into a static ArrayMesh resource and/or MeshInstance3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to root CSGShape3D node.");
		props["output_mesh_path"] = string_prop("Optional res:// path to save baked ArrayMesh (.tres/.res).");
		props["add_to_scene"] = boolean_prop("Add baked MeshInstance3D to the scene (default true).");
		props["output_name"] = string_prop("Node name for created MeshInstance3D (default 'CSGBakedMeshInstance3D').");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["mesh_path"] = string_prop();
		res["surface_count"] = integer_prop();
		res["vertex_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 13. geom.csg_bake_collision
	{
		AuthoringCommandSpec s;
		s.cmd = "geom.csg_bake_collision";
		s.summary = "Update and bake a CSGShape3D root hierarchy into a ConcavePolygonShape3D and/or CollisionShape3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to root CSGShape3D node.");
		props["output_shape_path"] = string_prop("Optional res:// path to save baked ConcavePolygonShape3D (.tres/.res).");
		props["add_to_scene"] = boolean_prop("Add CollisionShape3D to scene (default true).");
		props["create_static_body"] = boolean_prop("Wrap created CollisionShape3D inside a StaticBody3D (default false).");
		props["output_name"] = string_prop("Node name for created node (default 'CSGBakedCollisionShape3D').");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["shape_path"] = string_prop();
		res["face_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult GeometryService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace geom_svc_detail;
	// ---- 2D Sprite Silhouette Generators ----
	if (p_cmd == "geom.sprite_to_polygon") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String texture_path = p_args.get("texture_path", "");
		String target_node_path = p_args.get("target_node_path", "");
		bool replace_sprite = p_args.get("replace_sprite", false);
		String output_name = p_args.get("output_name", "");
		float simplification = (float)(double)p_args.get("simplification", 2.0);
		int shrink_pixels = (int)p_args.get("shrink_pixels", 0);
		int grow_pixels = (int)p_args.get("grow_pixels", 2);
		float alpha_threshold = (float)(double)p_args.get("alpha_threshold", 0.1);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Sprite2D *sprite = nullptr;
		Ref<Texture2D> standalone_tex;
		if (!node_path.is_empty()) {
			sprite = Object::cast_to<Sprite2D>(edit.find_node(node_path));
			if (!sprite) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Sprite2D not found at '%s'.", node_path));
			}
		} else if (!texture_path.is_empty()) {
			standalone_tex = load_texture_from_path(p_ctx, texture_path);
			if (standalone_tex.is_null()) {
				return AuthoringOpResult::failure("LOAD_FAILED", texture_path, vformat("Could not load Texture2D from '%s'.", texture_path));
			}
		} else {
			return AuthoringOpResult::failure("INVALID_ARGS", p_cmd, "Provide either 'node_path' (Sprite2D) or 'texture_path'.");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		SpriteSilhouetteData sil;
		if (!extract_sprite_silhouette(sprite, standalone_tex, simplification, shrink_pixels, grow_pixels, alpha_threshold, true, false, sil, err_res)) {
			return err_res;
		}
		if (sil.computed_outlines.is_empty()) {
			return AuthoringOpResult::failure("EMPTY_SILHOUETTE", node_path, "Extracted silhouette has no valid polygons.");
		}

		int total_points = 0;
		for (int i = 0; i < sil.computed_outlines.size(); i++) {
			total_points += sil.computed_outlines[i].size();
		}

		PackedVector2Array polygon;
		polygon.resize(total_points);
		Vector2 *polygon_w = polygon.ptrw();

		PackedVector2Array uvs;
		uvs.resize(total_points);
		Vector2 *uvs_w = uvs.ptrw();

		Array polys;
		polys.resize(sil.computed_outlines.size());

		int cur_idx = 0;
		for (int i = 0; i < sil.computed_outlines.size(); i++) {
			const Vector<Vector2> &outline = sil.computed_outlines[i];
			const Vector<Vector2> &uv_outline = sil.outline_uvs[i];
			PackedInt32Array pia;
			pia.resize(outline.size());
			int *pia_w = pia.ptrw();
			for (int pi = 0; pi < outline.size(); pi++) {
				polygon_w[cur_idx] = outline[pi];
				uvs_w[cur_idx] = uv_outline[pi];
				pia_w[pi] = cur_idx;
				cur_idx++;
			}
			polys[i] = pia;
		}

		Polygon2D *poly_node = nullptr;
		if (!target_node_path.is_empty()) {
			poly_node = Object::cast_to<Polygon2D>(edit.find_node(target_node_path));
			if (!poly_node) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", target_node_path, vformat("Target Polygon2D not found at '%s'.", target_node_path));
			}
		} else {
			poly_node = memnew(Polygon2D);
			if (!output_name.is_empty()) {
				poly_node->set_name(output_name);
			}
			if (sprite) {
				poly_node->set_offset(sprite->get_offset());
			}
			if (sprite && replace_sprite) {
				replace_node_in_scene(edit.root, sprite, poly_node);
				if (edit.owned_by_session && p_ctx.session) {
					p_ctx.session->set_open_scene(edit.res_path, edit.root, true);
				}
			} else if (sprite) {
				add_2d_sibling_or_child(edit.root, sprite, poly_node);
			} else {
				edit.root->add_child(poly_node, true);
				set_owner_recursive(poly_node, edit.root);
			}
		}

		poly_node->set_texture(sil.texture);
		poly_node->set_uv(uvs);
		poly_node->set_polygon(polygon);
		poly_node->set_polygons(polys);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(poly_node));
		out["polygon_count"] = sil.computed_outlines.size();
		out["vertex_count"] = total_points;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.sprite_to_mesh") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String texture_path = p_args.get("texture_path", "");
		bool replace_sprite = p_args.get("replace_sprite", false);
		String output_name = p_args.get("output_name", "");
		String output_mesh_path = to_res_path_safe(p_ctx, p_args.get("output_mesh_path", ""));
		float simplification = (float)(double)p_args.get("simplification", 2.0);
		int shrink_pixels = (int)p_args.get("shrink_pixels", 0);
		int grow_pixels = (int)p_args.get("grow_pixels", 2);
		float alpha_threshold = (float)(double)p_args.get("alpha_threshold", 0.1);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Sprite2D *sprite = nullptr;
		Ref<Texture2D> standalone_tex;
		if (!node_path.is_empty()) {
			sprite = Object::cast_to<Sprite2D>(edit.find_node(node_path));
			if (!sprite) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Sprite2D not found at '%s'.", node_path));
			}
		} else if (!texture_path.is_empty()) {
			standalone_tex = load_texture_from_path(p_ctx, texture_path);
			if (standalone_tex.is_null()) {
				return AuthoringOpResult::failure("LOAD_FAILED", texture_path, vformat("Could not load Texture2D from '%s'.", texture_path));
			}
		} else {
			return AuthoringOpResult::failure("INVALID_ARGS", p_cmd, "Provide either 'node_path' (Sprite2D) or 'texture_path'.");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		SpriteSilhouetteData sil;
		if (!extract_sprite_silhouette(sprite, standalone_tex, simplification, shrink_pixels, grow_pixels, alpha_threshold, false, true, sil, err_res)) {
			return err_res;
		}
		if (sil.mesh_vertices.size() < 3 || sil.mesh_indices.size() < 3) {
			return AuthoringOpResult::failure("INVALID_GEOMETRY", node_path, "Triangulation produced fewer than 3 vertices/indices.");
		}

		Ref<ArrayMesh> mesh;
		mesh.instantiate();
		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_VERTEX] = sil.mesh_vertices;
		arrays[Mesh::ARRAY_TEX_UV] = sil.mesh_uvs;
		arrays[Mesh::ARRAY_INDEX] = sil.mesh_indices;
		mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays, Array(), Dictionary(), Mesh::ARRAY_FLAG_USE_2D_VERTICES);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (!output_mesh_path.is_empty()) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, output_mesh_path);
			record_file_write(p_ctx, output_mesh_path);
			Error merr = ResourceSaver::save(mesh, output_mesh_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (merr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", output_mesh_path, vformat("Failed to save ArrayMesh '%s' (err %d).", output_mesh_path, (int)merr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		MeshInstance2D *mesh_inst = memnew(MeshInstance2D);
		mesh_inst->set_mesh(mesh);
		mesh_inst->set_texture(sil.texture);
		if (!output_name.is_empty()) {
			mesh_inst->set_name(output_name);
		}

		if (sprite && replace_sprite) {
			replace_node_in_scene(edit.root, sprite, mesh_inst);
			if (edit.owned_by_session && p_ctx.session) {
				p_ctx.session->set_open_scene(edit.res_path, edit.root, true);
			}
		} else if (sprite) {
			add_2d_sibling_or_child(edit.root, sprite, mesh_inst);
		} else {
			edit.root->add_child(mesh_inst, true);
			set_owner_recursive(mesh_inst, edit.root);
		}

		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(mesh_inst));
		out["vertex_count"] = sil.mesh_vertices.size();
		out["triangle_count"] = sil.mesh_indices.size() / 3;
		out["mesh_path"] = output_mesh_path;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.sprite_to_collision") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String parent_node_path = p_args.get("parent_node_path", "");
		bool create_static_body = p_args.get("create_static_body", false);
		float simplification = (float)(double)p_args.get("simplification", 2.0);
		int shrink_pixels = (int)p_args.get("shrink_pixels", 0);
		int grow_pixels = (int)p_args.get("grow_pixels", 2);
		float alpha_threshold = (float)(double)p_args.get("alpha_threshold", 0.1);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Sprite2D *sprite = Object::cast_to<Sprite2D>(edit.find_node(node_path));
		if (!sprite) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Sprite2D not found at '%s'.", node_path));
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		SpriteSilhouetteData sil;
		if (!extract_sprite_silhouette(sprite, Ref<Texture2D>(), simplification, shrink_pixels, grow_pixels, alpha_threshold, false, false, sil, err_res)) {
			return err_res;
		}
		if (sil.computed_outlines.is_empty()) {
			return AuthoringOpResult::failure("EMPTY_SILHOUETTE", node_path, "Extracted silhouette has no valid collision polygons.");
		}

		Node *custom_parent = nullptr;
		if (!parent_node_path.is_empty()) {
			custom_parent = edit.find_node(parent_node_path);
			if (!custom_parent) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", parent_node_path, vformat("Parent node not found at '%s'.", parent_node_path));
			}
		}

		Array created_nodes;
		int total_vertices = 0;

		Node *body_parent = custom_parent;
		if (create_static_body) {
			StaticBody2D *sb = memnew(StaticBody2D);
			if (custom_parent) {
				custom_parent->add_child(sb, true);
				set_owner_recursive(sb, edit.root);
			} else {
				sprite->add_child(sb, true);
				set_owner_recursive(sb, edit.root);
			}
			body_parent = sb;
			created_nodes.push_back(String(edit.root->get_path_to(sb)));
		}

		for (int i = 0; i < sil.computed_outlines.size(); i++) {
			CollisionPolygon2D *cp = memnew(CollisionPolygon2D);
			cp->set_polygon(sil.computed_outlines[i]);
			total_vertices += sil.computed_outlines[i].size();

			if (body_parent) {
				body_parent->add_child(cp, true);
				set_owner_recursive(cp, edit.root);
			} else {
				add_2d_sibling_or_child(edit.root, sprite, cp);
			}
			created_nodes.push_back(String(edit.root->get_path_to(cp)));
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["created_nodes"] = created_nodes;
		out["polygon_count"] = sil.computed_outlines.size();
		out["total_vertices"] = total_vertices;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.sprite_to_occluder") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		float simplification = (float)(double)p_args.get("simplification", 2.0);
		int shrink_pixels = (int)p_args.get("shrink_pixels", 0);
		int grow_pixels = (int)p_args.get("grow_pixels", 2);
		float alpha_threshold = (float)(double)p_args.get("alpha_threshold", 0.1);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Sprite2D *sprite = Object::cast_to<Sprite2D>(edit.find_node(node_path));
		if (!sprite) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Sprite2D not found at '%s'.", node_path));
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		SpriteSilhouetteData sil;
		if (!extract_sprite_silhouette(sprite, Ref<Texture2D>(), simplification, shrink_pixels, grow_pixels, alpha_threshold, false, false, sil, err_res)) {
			return err_res;
		}
		if (sil.computed_outlines.is_empty()) {
			return AuthoringOpResult::failure("EMPTY_SILHOUETTE", node_path, "Extracted silhouette has no valid occluder polygons.");
		}

		Array created_nodes;
		int total_vertices = 0;

		for (int i = 0; i < sil.computed_outlines.size(); i++) {
			const Vector<Vector2> &outline = sil.computed_outlines[i];
			Ref<OccluderPolygon2D> occ_poly;
			occ_poly.instantiate();
			PackedVector2Array pts;
			pts.resize(outline.size());
			Vector2 *pw = pts.ptrw();
			for (int j = 0; j < outline.size(); j++) {
				pw[j] = outline[j];
			}
			occ_poly->set_polygon(pts);
			total_vertices += outline.size();

			LightOccluder2D *occ = memnew(LightOccluder2D);
			occ->set_occluder_polygon(occ_poly);
			add_2d_sibling_or_child(edit.root, sprite, occ);
			created_nodes.push_back(String(edit.root->get_path_to(occ)));
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["created_nodes"] = created_nodes;
		out["occluder_count"] = sil.computed_outlines.size();
		out["total_vertices"] = total_vertices;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	// ---- 3D MeshInstance3D Generators ----
	if (p_cmd == "geom.mesh_create_trimesh_collision") {
		return create_3d_collisions_for_mesh(p_args, p_ctx, "trimesh");
	}
	if (p_cmd == "geom.mesh_create_convex_collision") {
		return create_3d_collisions_for_mesh(p_args, p_ctx, "convex");
	}
	if (p_cmd == "geom.mesh_create_vhacd_collisions") {
		return create_3d_collisions_for_mesh(p_args, p_ctx, "vhacd");
	}

	if (p_cmd == "geom.mesh_unwrap_uv2") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String mesh_path = to_res_path_safe(p_ctx, p_args.get("mesh_path", ""));
		String output_mesh_path = to_res_path_safe(p_ctx, p_args.get("output_mesh_path", ""));
		float texel_size = (float)(double)p_args.get("texel_size", 0.05);
		bool convert_primitive = p_args.get("convert_primitive_to_array_mesh", false);
		bool save_scene = p_args.get("save_scene", true);

		if (scene_path.is_empty() && mesh_path.is_empty()) {
			return AuthoringOpResult::failure("INVALID_ARGS", p_cmd, "Provide either 'scene_path' + 'node_path' or 'mesh_path'.");
		}

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		MeshInstance3D *mi = nullptr;
		Ref<Mesh> mesh;
		Transform3D unwrap_xform;

		if (!scene_path.is_empty()) {
			AuthoringOpResult err_res;
			if (!edit.load(scene_path, err_res)) {
				return err_res;
			}
			edit.attach_to_tree();
			mi = Object::cast_to<MeshInstance3D>(edit.find_node(node_path));
			if (!mi) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("MeshInstance3D not found at '%s'.", node_path));
			}
			mesh = mi->get_mesh();
			unwrap_xform = mi->get_global_transform();
		} else {
			mesh = ResourceLoader::load(mesh_path, "Mesh", ResourceFormatLoader::CACHE_MODE_IGNORE);
		}

		if (mesh.is_null()) {
			return AuthoringOpResult::failure("EMPTY_MESH", node_path.is_empty() ? mesh_path : node_path, "No valid Mesh resource to unwrap.");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Ref<Mesh> result_mesh;
		Ref<PrimitiveMesh> prim = mesh;
		if (prim.is_valid() && !convert_primitive) {
			prim->set_add_uv2(true);
			result_mesh = prim;
		} else {
			Ref<ArrayMesh> array_mesh;
			if (prim.is_valid()) {
				array_mesh.instantiate();
				array_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, prim->get_mesh_arrays());
				if (prim->get_material().is_valid()) {
					array_mesh->surface_set_material(0, prim->get_material());
				}
			} else {
				array_mesh = mesh;
			}

			if (array_mesh.is_null()) {
				return AuthoringOpResult::failure("UNSUPPORTED_MESH", node_path, "Contained Mesh is not an ArrayMesh or PrimitiveMesh.");
			}
			if (array_mesh->get_blend_shape_count() > 0) {
				return AuthoringOpResult::failure("BLEND_SHAPES_UNSUPPORTED", node_path, "Cannot lightmap-unwrap an ArrayMesh with blend shapes.");
			}
			for (int i = 0; i < array_mesh->get_surface_count(); i++) {
				if (array_mesh->surface_get_primitive_type(i) != Mesh::PRIMITIVE_TRIANGLES) {
					return AuthoringOpResult::failure("NON_TRIANGLE_SURFACE", node_path, vformat("Surface %d is not PRIMITIVE_TRIANGLES.", i));
				}
				if (!(array_mesh->surface_get_format(i) & Mesh::ARRAY_FORMAT_NORMAL)) {
					return AuthoringOpResult::failure("MISSING_NORMALS", node_path, vformat("Surface %d is missing normals required for lightmap_unwrap.", i));
				}
			}

			Ref<ArrayMesh> unwrapped = array_mesh->duplicate(false);
			Error uerr = unwrapped->lightmap_unwrap(unwrap_xform, texel_size);
			if (uerr != OK) {
				return AuthoringOpResult::failure("UNWRAP_FAILED", node_path.is_empty() ? mesh_path : node_path, vformat("ArrayMesh::lightmap_unwrap() failed (err %d).", (int)uerr));
			}
			result_mesh = unwrapped;
		}

		int uv2_vertex_count = 0;
		for (int i = 0; i < result_mesh->get_surface_count(); i++) {
			Array a = result_mesh->surface_get_arrays(i);
			if (a.size() > Mesh::ARRAY_TEX_UV2) {
				PackedVector2Array uv2 = a[Mesh::ARRAY_TEX_UV2];
				uv2_vertex_count += uv2.size();
			}
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		String saved_mesh_path = output_mesh_path;
		if (saved_mesh_path.is_empty() && !mesh_path.is_empty() && scene_path.is_empty()) {
			saved_mesh_path = mesh_path;
		}
		if (!saved_mesh_path.is_empty()) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, saved_mesh_path);
			record_file_write(p_ctx, saved_mesh_path);
			Error merr = ResourceSaver::save(result_mesh, saved_mesh_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (merr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", saved_mesh_path, vformat("Failed to save unwrapped mesh '%s' (err %d).", saved_mesh_path, (int)merr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		if (mi) {
			mi->set_mesh(result_mesh);
			if (save_scene) {
				const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
				Error serr = edit.save();
				if (serr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
				}
				save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
			}
		}

		Size2i lm_hint = result_mesh->get_lightmap_size_hint();
		Array hint_arr;
		hint_arr.push_back(lm_hint.x);
		hint_arr.push_back(lm_hint.y);

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = mi ? String(edit.root->get_path_to(mi)) : String();
		out["mesh_path"] = saved_mesh_path;
		out["surface_count"] = result_mesh->get_surface_count();
		out["uv2_vertex_count"] = uv2_vertex_count;
		out["lightmap_size_hint"] = hint_arr;
		out["texel_size"] = texel_size;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.mesh_generate_lods") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String mesh_path = to_res_path_safe(p_ctx, p_args.get("mesh_path", ""));
		String output_mesh_path = to_res_path_safe(p_ctx, p_args.get("output_mesh_path", ""));
		float normal_merge_angle = (float)(double)p_args.get("normal_merge_angle", 60.0);
		bool save_scene = p_args.get("save_scene", true);

		if (scene_path.is_empty() && mesh_path.is_empty()) {
			return AuthoringOpResult::failure("INVALID_ARGS", p_cmd, "Provide either 'scene_path' + 'node_path' or 'mesh_path'.");
		}

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		MeshInstance3D *mi = nullptr;
		Ref<Mesh> mesh;
		if (!scene_path.is_empty()) {
			AuthoringOpResult err_res;
			if (!edit.load(scene_path, err_res)) {
				return err_res;
			}
			mi = Object::cast_to<MeshInstance3D>(edit.find_node(node_path));
			if (!mi) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("MeshInstance3D not found at '%s'.", node_path));
			}
			mesh = mi->get_mesh();
		} else {
			mesh = ResourceLoader::load(mesh_path, "Mesh", ResourceFormatLoader::CACHE_MODE_IGNORE);
		}

		if (mesh.is_null()) {
			return AuthoringOpResult::failure("EMPTY_MESH", node_path.is_empty() ? mesh_path : node_path, "No valid Mesh resource for LOD generation.");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Ref<ImporterMesh> imp = ImporterMesh::from_mesh(mesh);
		if (imp.is_null()) {
			return AuthoringOpResult::failure("LOD_FAILED", node_path, "Failed to convert Mesh to ImporterMesh.");
		}
		imp->generate_lods(Math::deg_to_rad(normal_merge_angle), Array());
		Ref<ArrayMesh> out_mesh = imp->get_mesh();
		if (out_mesh.is_null()) {
			return AuthoringOpResult::failure("LOD_FAILED", node_path, "ImporterMesh::get_mesh() returned null.");
		}

		Array lod_counts;
		int total_lods = 0;
		for (int i = 0; i < out_mesh->get_surface_count(); i++) {
			Dictionary lods = out_mesh->surface_get_lods(i);
			lod_counts.push_back(lods.size());
			total_lods += lods.size();
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		String saved_mesh_path = output_mesh_path;
		if (saved_mesh_path.is_empty() && !mesh_path.is_empty() && scene_path.is_empty()) {
			saved_mesh_path = mesh_path;
		}
		if (!saved_mesh_path.is_empty()) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, saved_mesh_path);
			record_file_write(p_ctx, saved_mesh_path);
			Error merr = ResourceSaver::save(out_mesh, saved_mesh_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (merr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", saved_mesh_path, vformat("Failed to save mesh '%s' (err %d).", saved_mesh_path, (int)merr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		if (mi) {
			mi->set_mesh(out_mesh);
			if (save_scene) {
				const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
				Error serr = edit.save();
				if (serr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
				}
				save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
			}
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["mesh_path"] = saved_mesh_path;
		out["surface_count"] = out_mesh->get_surface_count();
		out["lod_counts"] = lod_counts;
		out["total_lods"] = total_lods;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.mesh_create_outline") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		float margin = (float)(double)p_args.get("margin", 0.05);
		String output_name = p_args.get("output_name", "");
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(edit.find_node(node_path));
		if (!mi) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("MeshInstance3D not found at '%s'.", node_path));
		}

		Ref<Mesh> mesh = mi->get_mesh();
		if (mesh.is_null() || mesh->get_surface_count() == 0) {
			return AuthoringOpResult::failure("EMPTY_MESH", node_path, "MeshInstance3D has no mesh surfaces.");
		}
		if (mesh->get_surface_count() == 1 && mesh->surface_get_primitive_type(0) != Mesh::PRIMITIVE_TRIANGLES) {
			return AuthoringOpResult::failure("NON_TRIANGLE_SURFACE", node_path, "Mesh primitive type is not PRIMITIVE_TRIANGLES.");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Ref<Mesh> outline_mesh = mesh->create_outline(margin);
		if (outline_mesh.is_null()) {
			return AuthoringOpResult::failure("OUTLINE_FAILED", node_path, "Mesh::create_outline() returned null.");
		}

		MeshInstance3D *outline_node = memnew(MeshInstance3D);
		outline_node->set_mesh(outline_mesh);
		if (!output_name.is_empty()) {
			outline_node->set_name(output_name);
		} else {
			outline_node->set_name(String(mi->get_name()) + "_Outline");
		}

		Node *skeleton = mi->get_node_or_null(mi->get_skeleton_path());
		if (skeleton && mi->get_skin().is_valid()) {
			outline_node->set_skin(mi->get_skin());
			outline_node->set_skeleton_path("../" + String(mi->get_path_to(skeleton)));
		}

		mi->add_child(outline_node, true);
		outline_node->set_owner(edit.root);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(outline_node));
		out["surface_count"] = outline_mesh->get_surface_count();
		out["margin"] = margin;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "geom.multimesh_populate") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String surface_node_path = p_args.get("surface_node_path", "");
		String mesh_node_path = p_args.get("mesh_node_path", "");
		String mesh_path = to_res_path_safe(p_ctx, p_args.get("mesh_path", ""));
		int amount = MAX(1, (int)p_args.get("amount", 128));
		String axis_str = String(p_args.get("axis", "y")).to_lower();
		float tilt_random = (float)(double)p_args.get("tilt_random", 0.0);
		float rotate_random = (float)(double)p_args.get("rotate_random", 0.0);
		float scale_random = (float)(double)p_args.get("scale_random", 0.0);
		float scale_val = (float)(double)p_args.get("scale", 1.0);
		bool has_seed = p_args.has("seed");
		uint64_t seed = has_seed ? (uint64_t)(int64_t)p_args["seed"] : 0;
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		MultiMeshInstance3D *mmi = Object::cast_to<MultiMeshInstance3D>(edit.find_node(node_path));
		if (!mmi) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("MultiMeshInstance3D not found at '%s'.", node_path));
		}

		MeshInstance3D *ss_instance = Object::cast_to<MeshInstance3D>(edit.find_node(surface_node_path));
		if (!ss_instance || ss_instance->get_mesh().is_null()) {
			return AuthoringOpResult::failure("INVALID_SURFACE", surface_node_path, vformat("Surface MeshInstance3D with valid mesh not found at '%s'.", surface_node_path));
		}

		Ref<Mesh> source_mesh;
		if (!mesh_path.is_empty()) {
			source_mesh = ResourceLoader::load(mesh_path, "Mesh");
		} else if (!mesh_node_path.is_empty()) {
			MeshInstance3D *ms_inst = Object::cast_to<MeshInstance3D>(edit.find_node(mesh_node_path));
			if (!ms_inst || ms_inst->get_mesh().is_null()) {
				return AuthoringOpResult::failure("INVALID_MESH_SOURCE", mesh_node_path, vformat("Source MeshInstance3D with mesh not found at '%s'.", mesh_node_path));
			}
			source_mesh = ms_inst->get_mesh();
		} else if (mmi->get_multimesh().is_valid() && mmi->get_multimesh()->get_mesh().is_valid()) {
			source_mesh = mmi->get_multimesh()->get_mesh();
		}

		if (source_mesh.is_null()) {
			return AuthoringOpResult::failure("EMPTY_MESH", node_path, "No source mesh specified (set mesh_node_path, mesh_path, or MultiMesh.mesh).");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Transform3D geom_xform = mmi->get_global_transform().affine_inverse() * ss_instance->get_global_transform();
		Vector<Face3> geometry = ss_instance->get_mesh()->get_faces();
		if (geometry.is_empty()) {
			return AuthoringOpResult::failure("EMPTY_SURFACE", surface_node_path, "Target surface mesh has no faces.");
		}

		Face3 *w = geometry.ptrw();
		for (int i = 0; i < geometry.size(); i++) {
			for (int j = 0; j < 3; j++) {
				w[i].vertex[j] = geom_xform.xform(w[i].vertex[j]);
			}
		}

		const Face3 *r = geometry.ptr();
		float area_accum = 0.0f;
		LocalVector<float> area_cdf;
		LocalVector<int> valid_face_indices;
		area_cdf.reserve((uint32_t)geometry.size());
		valid_face_indices.reserve((uint32_t)geometry.size());
		for (int i = 0; i < geometry.size(); i++) {
			float area = r[i].get_area();
			if (area < CMP_EPSILON) {
				continue;
			}
			area_accum += area;
			area_cdf.push_back(area_accum);
			valid_face_indices.push_back(i);
		}
		if (area_cdf.is_empty() || area_accum <= 0.0f) {
			return AuthoringOpResult::failure("DEGENERATE_SURFACE", surface_node_path, "Target surface mesh has zero total face area.");
		}

		Ref<MultiMesh> multimesh;
		multimesh.instantiate();
		multimesh->set_mesh(source_mesh);
		multimesh->set_transform_format(MultiMesh::TRANSFORM_3D);
		multimesh->set_use_colors(false);
		multimesh->set_use_custom_data(false);
		multimesh->set_instance_count(amount);

		Transform3D axis_xform;
		if (axis_str == "z") {
			axis_xform.rotate(Vector3(1, 0, 0), -Math::PI * 0.5);
		} else if (axis_str == "x") {
			axis_xform.rotate(Vector3(0, 0, 1), -Math::PI * 0.5);
		}

		Ref<RandomNumberGenerator> rng;
		rng.instantiate();
		if (has_seed) {
			rng->set_seed(seed);
		} else {
			rng->randomize();
		}

		PackedFloat32Array instance_buffer;
		instance_buffer.resize(amount * 12);
		float *buf_w = instance_buffer.ptrw();

		const float *cdf_begin = area_cdf.ptr();
		const float *cdf_end = cdf_begin + area_cdf.size();
		const int *face_idx_ptr = valid_face_indices.ptr();

		for (int i = 0; i < amount; i++) {
			float areapos = rng->randf_range(0.0f, area_accum);
			const float *it = std::lower_bound(cdf_begin, cdf_end, areapos);
			uint32_t slot = (it == cdf_end) ? (area_cdf.size() - 1) : (uint32_t)(it - cdf_begin);
			const Face3 &face = r[face_idx_ptr[slot]];

			float u = Math::sqrt(rng->randf());
			float v = rng->randf();
			Vector3 pos = face.vertex[0] * (1.0f - u) + face.vertex[1] * (u * (1.0f - v)) + face.vertex[2] * (u * v);
			Vector3 normal = face.get_plane().normal;
			Vector3 op_axis = (face.vertex[0] - face.vertex[1]).normalized();
			if (op_axis.is_zero_approx() || normal.cross(op_axis).is_zero_approx()) {
				op_axis = normal.cross(Vector3(0, 1, 0)).is_zero_approx() ? Vector3(1, 0, 0) : Vector3(0, 1, 0);
			}

			Transform3D xform;
			xform.set_look_at(pos, pos + op_axis, normal);
			xform = xform * axis_xform;

			Basis post_xform;
			post_xform.rotate(xform.basis.get_column(1), -rng->randf_range(-rotate_random, rotate_random) * Math::PI);
			post_xform.rotate(xform.basis.get_column(2), -rng->randf_range(-tilt_random, tilt_random) * Math::PI);
			post_xform.rotate(xform.basis.get_column(0), -rng->randf_range(-tilt_random, tilt_random) * Math::PI);
			xform.basis = post_xform * xform.basis;

			float s = MAX(0.001f, scale_val + rng->randf_range(-scale_random, scale_random));
			xform.basis.scale(Vector3(s, s, s));

			float *dst = buf_w + (size_t)i * 12;
			dst[0] = (float)xform.basis.rows[0][0];
			dst[1] = (float)xform.basis.rows[0][1];
			dst[2] = (float)xform.basis.rows[0][2];
			dst[3] = (float)xform.origin.x;
			dst[4] = (float)xform.basis.rows[1][0];
			dst[5] = (float)xform.basis.rows[1][1];
			dst[6] = (float)xform.basis.rows[1][2];
			dst[7] = (float)xform.origin.y;
			dst[8] = (float)xform.basis.rows[2][0];
			dst[9] = (float)xform.basis.rows[2][1];
			dst[10] = (float)xform.basis.rows[2][2];
			dst[11] = (float)xform.origin.z;
		}

		multimesh->set_buffer(instance_buffer);
		mmi->set_multimesh(multimesh);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(mmi));
		out["instance_count"] = amount;
		out["surface_face_count"] = geometry.size();
		out["total_surface_area"] = area_accum;
		out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	// ---- CSGShape3D Baking ----
	if (p_cmd == "geom.csg_bake_mesh" || p_cmd == "geom.csg_bake_collision") {
#ifndef MODULE_CSG_ENABLED
		return AuthoringOpResult::failure("MODULE_DISABLED", p_cmd, "CSG module is disabled in this build.");
#else
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		bool add_to_scene = p_args.get("add_to_scene", true);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedSceneEdit edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		CSGShape3D *csg = Object::cast_to<CSGShape3D>(edit.find_node(node_path));
		if (!csg) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("CSGShape3D not found at '%s'.", node_path));
		}
		if (!csg->is_root_shape()) {
			return AuthoringOpResult::failure("NOT_ROOT_CSG", node_path, "CSG baking must target a root CSGShape3D (not nested inside another CSGShape3D).");
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		csg->update_shape();

		if (p_cmd == "geom.csg_bake_mesh") {
			Ref<ArrayMesh> mesh = csg->bake_static_mesh();
			if (mesh.is_null() || mesh->get_surface_count() == 0) {
				return AuthoringOpResult::failure("EMPTY_CSG", node_path, "CSGShape3D::bake_static_mesh() produced an empty mesh.");
			}

			int total_verts = 0;
			for (int i = 0; i < mesh->get_surface_count(); i++) {
				total_verts += mesh->surface_get_array_len(i);
			}
			const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

			uint64_t save_usec = 0;
			String output_mesh_path = to_res_path_safe(p_ctx, p_args.get("output_mesh_path", ""));
			if (!output_mesh_path.is_empty()) {
				const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
				ensure_parent_dir(p_ctx, output_mesh_path);
				record_file_write(p_ctx, output_mesh_path);
				Error merr = ResourceSaver::save(mesh, output_mesh_path, ResourceSaver::FLAG_CHANGE_PATH);
				if (merr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", output_mesh_path, vformat("Failed to save CSG mesh '%s' (err %d).", output_mesh_path, (int)merr));
				}
				save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
			}

			String created_node_path;
			if (add_to_scene) {
				MeshInstance3D *mi = memnew(MeshInstance3D);
				mi->set_mesh(mesh);
				String out_name = p_args.get("output_name", "CSGBakedMeshInstance3D");
				mi->set_name(out_name.is_empty() ? "CSGBakedMeshInstance3D" : out_name);
				if (csg != edit.root && csg->get_parent()) {
					mi->set_transform(csg->get_transform());
					csg->add_sibling(mi, true);
				} else {
					csg->add_child(mi, true);
				}
				mi->set_owner(edit.root);
				created_node_path = String(edit.root->get_path_to(mi));

				if (save_scene) {
					const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
					Error serr = edit.save();
					if (serr != OK) {
						return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
					}
					save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
				}
			}

			Dictionary out;
			out["scene_path"] = edit.res_path;
			out["node_path"] = created_node_path;
			out["mesh_path"] = output_mesh_path;
			out["surface_count"] = mesh->get_surface_count();
			out["vertex_count"] = total_verts;
			out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
			return AuthoringOpResult::success(out);
		} else {
			Ref<ConcavePolygonShape3D> shape = csg->bake_collision_shape();
			if (shape.is_null() || shape->get_faces().is_empty()) {
				return AuthoringOpResult::failure("EMPTY_CSG", node_path, "CSGShape3D::bake_collision_shape() produced an empty collision shape.");
			}
			const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

			uint64_t save_usec = 0;
			String output_shape_path = to_res_path_safe(p_ctx, p_args.get("output_shape_path", ""));
			if (!output_shape_path.is_empty()) {
				const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
				ensure_parent_dir(p_ctx, output_shape_path);
				record_file_write(p_ctx, output_shape_path);
				Error merr = ResourceSaver::save(shape, output_shape_path, ResourceSaver::FLAG_CHANGE_PATH);
				if (merr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", output_shape_path, vformat("Failed to save CSG collision shape '%s' (err %d).", output_shape_path, (int)merr));
				}
				save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
			}

			String created_node_path;
			if (add_to_scene) {
				bool create_static_body = p_args.get("create_static_body", false);
				String out_name = p_args.get("output_name", "CSGBakedCollisionShape3D");
				CollisionShape3D *cshape = memnew(CollisionShape3D);
				cshape->set_shape(shape);
				cshape->set_name(out_name.is_empty() ? "CSGBakedCollisionShape3D" : out_name);

				Node *inserted = cshape;
				if (create_static_body) {
					StaticBody3D *sb = memnew(StaticBody3D);
					sb->set_name("CSGBakedStaticBody3D");
					sb->add_child(cshape, true);
					inserted = sb;
				}

				if (csg != edit.root && csg->get_parent()) {
					Object::cast_to<Node3D>(inserted)->set_transform(csg->get_transform());
					csg->add_sibling(inserted, true);
				} else {
					csg->add_child(inserted, true);
				}
				set_owner_recursive(inserted, edit.root);
				created_node_path = String(edit.root->get_path_to(inserted));

				if (save_scene) {
					const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
					Error serr = edit.save();
					if (serr != OK) {
						return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
					}
					save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
				}
			}

			Dictionary out;
			out["scene_path"] = edit.res_path;
			out["node_path"] = created_node_path;
			out["shape_path"] = output_shape_path;
			out["face_count"] = shape->get_faces().size() / 3;
			out["timing_usec"] = make_geom_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
			return AuthoringOpResult::success(out);
		}
#endif
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("GeometryService does not handle command '%s'.", p_cmd));
}

void register_geometry_service() {
	AuthoringServiceRegistry::register_service(memnew(GeometryService));
}
