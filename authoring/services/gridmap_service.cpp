/**************************************************************************/
/*  gridmap_service.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "gridmap_service.h"

#include "authoring/core/authoring_session.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "modules/gridmap/grid_map.h"
#include "scene/main/node.h"
#include "scene/resources/3d/mesh_library.h"
#include "scene/resources/packed_scene.h"

#include <algorithm>

namespace GridMapServiceInternal {

static String resolve_abs_path(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session) {
		return p_ctx.session->resolve_path(p_path);
	}
	if (p_path.begins_with("res://") || p_path.begins_with("user://")) {
		return ProjectSettings::get_singleton()->globalize_path(p_path);
	}
	if (!p_ctx.project_root.is_empty() && p_path.is_relative_path()) {
		return p_ctx.project_root.path_join(p_path);
	}
	return p_path;
}

static String resolve_res_path(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session) {
		return p_ctx.session->to_res_path(p_path);
	}
	if (p_path.begins_with("res://")) {
		return p_path;
	}
	return ProjectSettings::get_singleton()->localize_path(p_path);
}

static void record_dir_chain(AuthoringContext &p_ctx, const String &p_abs_dir) {
	if (p_abs_dir.is_empty() || DirAccess::dir_exists_absolute(p_abs_dir)) {
		return;
	}
	Vector<String> missing;
	String cur = p_abs_dir;
	while (!cur.is_empty() && !DirAccess::dir_exists_absolute(cur)) {
		missing.push_back(cur);
		String parent = cur.get_base_dir();
		if (parent == cur) {
			break;
		}
		cur = parent;
	}
	DirAccess::make_dir_recursive_absolute(p_abs_dir);
	if (p_ctx.session) {
		for (int i = missing.size() - 1; i >= 0; i--) {
			p_ctx.session->transaction().record_dir_creation(missing[i]);
		}
	}
}

static bool parse_vec3i(const Variant &p_val, Vector3i &r_out) {
	if (p_val.get_type() == Variant::VECTOR3I) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::VECTOR3) {
		Vector3 v = p_val;
		r_out = Vector3i((int)Math::round(v.x), (int)Math::round(v.y), (int)Math::round(v.z));
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 3) {
			r_out = Vector3i((int)arr[0], (int)arr[1], (int)arr[2]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y") && d.has("z")) {
			r_out = Vector3i((int)d["x"], (int)d["y"], (int)d["z"]);
			return true;
		}
	}
	return false;
}

static Array vec3i_to_array(const Vector3i &p_v) {
	Array a;
	a.push_back(p_v.x);
	a.push_back(p_v.y);
	a.push_back(p_v.z);
	return a;
}

struct SceneHandle {
	String res_path;
	String abs_path;
	Node *root = nullptr;
	bool owned_by_session = false;

	void release() {
		if (root && !owned_by_session) {
			memdelete(root);
		}
		root = nullptr;
	}

	~SceneHandle() {
		release();
	}
};

static bool open_scene_for_edit(AuthoringContext &p_ctx, const String &p_scene_path, SceneHandle &r_handle, AuthoringOpResult &r_err) {
	r_handle.res_path = resolve_res_path(p_ctx, p_scene_path);
	r_handle.abs_path = resolve_abs_path(p_ctx, p_scene_path);

	if (p_ctx.session && p_ctx.session->has_open_scene(r_handle.res_path)) {
		r_handle.root = p_ctx.session->get_open_scene(r_handle.res_path);
		r_handle.owned_by_session = true;
		if (r_handle.root) {
			return true;
		}
	}

	if (!FileAccess::exists(r_handle.abs_path) && !ResourceLoader::exists(r_handle.res_path)) {
		r_err = AuthoringOpResult::failure("SCENE_NOT_FOUND", p_scene_path, vformat("Scene file not found: %s", p_scene_path));
		return false;
	}

	Ref<PackedScene> ps = ResourceLoader::load(r_handle.res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
	if (ps.is_null()) {
		r_err = AuthoringOpResult::failure("SCENE_LOAD_FAILED", p_scene_path, vformat("Failed to load PackedScene: %s", p_scene_path));
		return false;
	}

	r_handle.root = ps->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	if (!r_handle.root) {
		r_err = AuthoringOpResult::failure("SCENE_INSTANTIATE_FAILED", p_scene_path, vformat("Failed to instantiate PackedScene: %s", p_scene_path));
		return false;
	}
	r_handle.owned_by_session = false;
	return true;
}

static Node *resolve_node_in_scene(Node *p_root, const String &p_node_path) {
	if (!p_root) {
		return nullptr;
	}
	String trimmed = p_node_path.strip_edges();
	if (trimmed.is_empty() || trimmed == "." || trimmed == "/root") {
		return p_root;
	}
	if (trimmed == p_root->get_name()) {
		return p_root;
	}
	String rel = trimmed;
	if (rel.begins_with("./")) {
		rel = rel.substr(2);
	} else if (rel.begins_with(String(p_root->get_name()) + "/")) {
		rel = rel.substr(String(p_root->get_name()).length() + 1);
	}
	return p_root->get_node_or_null(NodePath(rel));
}

static GridMap *find_gridmap(SceneHandle &p_handle, const String &p_node_path, AuthoringOpResult &r_err) {
	Node *node = resolve_node_in_scene(p_handle.root, p_node_path);
	if (!node) {
		r_err = AuthoringOpResult::failure("NODE_NOT_FOUND", p_node_path, vformat("Node not found in scene '%s': %s", p_handle.res_path, p_node_path));
		return nullptr;
	}
	GridMap *gm = Object::cast_to<GridMap>(node);
	if (!gm) {
		r_err = AuthoringOpResult::failure("INVALID_NODE_TYPE", p_node_path, vformat("Node '%s' is '%s', expected GridMap.", p_node_path, node->get_class()));
		return nullptr;
	}
	return gm;
}

static Error save_scene_handle(AuthoringContext &p_ctx, SceneHandle &p_handle) {
	if (p_ctx.dry_run) {
		return OK;
	}
	record_dir_chain(p_ctx, p_handle.abs_path.get_base_dir());
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(p_handle.abs_path);
		p_ctx.session->transaction().record_resource_cache_touch(p_handle.res_path);
	}
	Ref<PackedScene> packed;
	packed.instantiate();
	Error err = packed->pack(p_handle.root);
	if (err != OK) {
		return err;
	}
	err = ResourceSaver::save(packed, p_handle.res_path);
	if (err == OK && p_ctx.session && p_handle.owned_by_session) {
		p_ctx.session->mark_scene_dirty(p_handle.res_path, false);
	}
	return err;
}

static bool resolve_item_id(GridMap *p_gm, const Dictionary &p_dict, const String &p_target, int &r_item, AuthoringOpResult &r_err) {
	if (p_dict.has("item_name")) {
		String name = String(p_dict["item_name"]);
		Ref<MeshLibrary> ml = p_gm->get_mesh_library();
		if (ml.is_null()) {
			r_err = AuthoringOpResult::failure("MISSING_MESH_LIBRARY", p_target, vformat("Cannot resolve item_name '%s': GridMap has no MeshLibrary assigned.", name));
			return false;
		}
		int found = ml->find_item_by_name(name);
		if (found < 0) {
			r_err = AuthoringOpResult::failure("ITEM_NOT_FOUND", p_target, vformat("MeshLibrary has no item named '%s'.", name));
			return false;
		}
		r_item = found;
		return true;
	}

	if (!p_dict.has("item")) {
		r_err = AuthoringOpResult::failure("INVALID_ARGS", p_target, "Must provide either 'item' (int) or 'item_name' (string).");
		return false;
	}

	Variant iv = p_dict["item"];
	if (iv.get_type() == Variant::STRING) {
		String name = iv;
		Ref<MeshLibrary> ml = p_gm->get_mesh_library();
		if (ml.is_null()) {
			r_err = AuthoringOpResult::failure("MISSING_MESH_LIBRARY", p_target, vformat("Cannot resolve item '%s': GridMap has no MeshLibrary assigned.", name));
			return false;
		}
		int found = ml->find_item_by_name(name);
		if (found < 0) {
			r_err = AuthoringOpResult::failure("ITEM_NOT_FOUND", p_target, vformat("MeshLibrary has no item named '%s'.", name));
			return false;
		}
		r_item = found;
		return true;
	}

	if (iv.get_type() == Variant::INT || iv.get_type() == Variant::FLOAT) {
		r_item = (int)iv;
		return true;
	}

	r_err = AuthoringOpResult::failure("INVALID_ARGS", p_target, "'item' must be an integer item ID (or -1 to clear) or a MeshLibrary item name.");
	return false;
}

static bool attach_optional_mesh_library(const AuthoringContext &p_ctx, GridMap *p_gm, const Dictionary &p_args, AuthoringOpResult &r_err) {
	if (!p_args.has("mesh_library_path")) {
		return true;
	}
	String ml_path = String(p_args["mesh_library_path"]);
	String res_path = resolve_res_path(p_ctx, ml_path);
	String abs_path = resolve_abs_path(p_ctx, ml_path);
	if (!FileAccess::exists(abs_path) && !ResourceLoader::exists(res_path)) {
		r_err = AuthoringOpResult::failure("RESOURCE_NOT_FOUND", ml_path, vformat("MeshLibrary file not found: %s", ml_path));
		return false;
	}
	Ref<MeshLibrary> ml = ResourceLoader::load(res_path, "MeshLibrary", ResourceFormatLoader::CACHE_MODE_REPLACE);
	if (ml.is_null()) {
		r_err = AuthoringOpResult::failure("INVALID_RESOURCE_TYPE", ml_path, vformat("Resource is not a MeshLibrary: %s", ml_path));
		return false;
	}
	p_gm->set_mesh_library(ml);
	return true;
}

static bool read_flat_int_arg(const Variant &p_v, int &r_out) {
	const Variant::Type t = p_v.get_type();
	if (t == Variant::INT) {
		r_out = (int)(int64_t)p_v;
		return true;
	}
	if (t == Variant::FLOAT) {
		const double d = (double)p_v;
		if (Math::is_finite(d) && Math::floor(d) == d) {
			r_out = (int)(int64_t)d;
			return true;
		}
	}
	return false;
}

static AuthoringOpResult cmd_gridmap_set_cells(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	const bool has_cells = p_args.has("cells") && p_args["cells"].get_type() != Variant::NIL;
	const bool has_cells_flat = p_args.has("cells_flat") && p_args["cells_flat"].get_type() != Variant::NIL;
	if (scene_path.is_empty() || (!has_cells && !has_cells_flat)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "gridmap.set_cells", "Requires 'scene_path' and either 'cells' or 'cells_flat' array.");
	}
	if (has_cells && p_args["cells"].get_type() != Variant::ARRAY) {
		return AuthoringOpResult::failure("INVALID_ARGS", "cells", "'cells' must be an array of cell objects.");
	}
	if (has_cells_flat) {
		const Variant::Type ft = p_args["cells_flat"].get_type();
		if (ft != Variant::ARRAY && ft != Variant::PACKED_INT32_ARRAY && ft != Variant::PACKED_INT64_ARRAY) {
			return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", "'cells_flat' must be an integer array with stride 5 [x, y, z, item, orientation, ...].");
		}
	}

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	GridMap *gm = find_gridmap(handle, node_path, err_res);
	if (!gm) {
		return err_res;
	}

	if (!attach_optional_mesh_library(p_ctx, gm, p_args, err_res)) {
		return err_res;
	}

	int set_count = 0;

	if (has_cells_flat) {
		const Variant &flat_v = p_args["cells_flat"];
		if (flat_v.get_type() == Variant::PACKED_INT32_ARRAY) {
			PackedInt32Array flat = flat_v;
			if ((flat.size() % 5) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 5 [x, y, z, item, orientation].", flat.size()));
			}
			const int32_t *ptr = flat.ptr();
			const int count = flat.size() / 5;
			for (int i = 0; i < count; i++) {
				const int base = i * 5;
				const int orientation = ptr[base + 4];
				if (orientation < 0 || orientation >= 24) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells_flat[%d]", base + 4), "Cell 'orientation' must be an orthogonal index in 0..23.");
				}
				gm->set_cell_item(Vector3i(ptr[base + 0], ptr[base + 1], ptr[base + 2]), ptr[base + 3], orientation);
				set_count++;
			}
		} else if (flat_v.get_type() == Variant::PACKED_INT64_ARRAY) {
			PackedInt64Array flat = flat_v;
			if ((flat.size() % 5) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 5 [x, y, z, item, orientation].", flat.size()));
			}
			const int64_t *ptr = flat.ptr();
			const int count = flat.size() / 5;
			for (int i = 0; i < count; i++) {
				const int base = i * 5;
				const int orientation = (int)ptr[base + 4];
				if (orientation < 0 || orientation >= 24) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells_flat[%d]", base + 4), "Cell 'orientation' must be an orthogonal index in 0..23.");
				}
				gm->set_cell_item(Vector3i((int)ptr[base + 0], (int)ptr[base + 1], (int)ptr[base + 2]), (int)ptr[base + 3], orientation);
				set_count++;
			}
		} else {
			Array flat = flat_v;
			if ((flat.size() % 5) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 5 [x, y, z, item, orientation].", flat.size()));
			}
			const int count = flat.size() / 5;
			for (int i = 0; i < count; i++) {
				const int base = i * 5;
				int x = 0, y = 0, z = 0, item = GridMap::INVALID_CELL_ITEM, orientation = 0;
				if (!read_flat_int_arg(flat[base + 0], x) ||
						!read_flat_int_arg(flat[base + 1], y) ||
						!read_flat_int_arg(flat[base + 2], z) ||
						!read_flat_int_arg(flat[base + 3], item) ||
						!read_flat_int_arg(flat[base + 4], orientation)) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells_flat[%d]", base), "All elements of 'cells_flat' must be integers.");
				}
				if (orientation < 0 || orientation >= 24) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells_flat[%d]", base + 4), "Cell 'orientation' must be an orthogonal index in 0..23.");
				}
				gm->set_cell_item(Vector3i(x, y, z), item, orientation);
				set_count++;
			}
		}
	}

	if (has_cells) {
		Array cells = p_args["cells"];
		for (int i = 0; i < cells.size(); i++) {
			if (cells[i].get_type() != Variant::DICTIONARY) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d]", i), "Each cell entry must be an object {pos:[x,y,z], item|item_name, orientation?}.");
			}
			Dictionary cd = cells[i];
			Vector3i pos;
			if (!parse_vec3i(cd.get("pos", Variant()), pos)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d].pos", i), "Cell 'pos' must be [x, y, z].");
			}
			int item = GridMap::INVALID_CELL_ITEM;
			if (!resolve_item_id(gm, cd, vformat("cells[%d]", i), item, err_res)) {
				return err_res;
			}
			int orientation = (int)cd.get("orientation", 0);
			if (orientation < 0 || orientation >= 24) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d].orientation", i), "Cell 'orientation' must be an orthogonal index in 0..23.");
			}
			gm->set_cell_item(pos, item, orientation);
			set_count++;
		}
	}

	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["set_count"] = set_count;
	out["total_used_cells"] = gm->get_used_cells().size();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_gridmap_fill_box(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty() || !p_args.has("from") || !p_args.has("to")) {
		return AuthoringOpResult::failure("INVALID_ARGS", "gridmap.fill_box", "Requires 'scene_path', 'from' [x0,y0,z0], and 'to' [x1,y1,z1].");
	}

	Vector3i from_c, to_c;
	if (!parse_vec3i(p_args["from"], from_c) || !parse_vec3i(p_args["to"], to_c)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "'from' and 'to' must be [x, y, z] integer vectors.");
	}

	int orientation = (int)p_args.get("orientation", 0);
	if (orientation < 0 || orientation >= 24) {
		return AuthoringOpResult::failure("INVALID_ARGS", "orientation", "'orientation' must be an orthogonal index in 0..23.");
	}
	bool hollow = p_args.get("hollow", false);

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	GridMap *gm = find_gridmap(handle, node_path, err_res);
	if (!gm) {
		return err_res;
	}

	if (!attach_optional_mesh_library(p_ctx, gm, p_args, err_res)) {
		return err_res;
	}

	int item = GridMap::INVALID_CELL_ITEM;
	if (!resolve_item_id(gm, p_args, "gridmap.fill_box", item, err_res)) {
		return err_res;
	}

	int x0 = MIN(from_c.x, to_c.x);
	int y0 = MIN(from_c.y, to_c.y);
	int z0 = MIN(from_c.z, to_c.z);
	int x1 = MAX(from_c.x, to_c.x);
	int y1 = MAX(from_c.y, to_c.y);
	int z1 = MAX(from_c.z, to_c.z);

	int filled = 0;
	for (int y = y0; y <= y1; y++) {
		for (int z = z0; z <= z1; z++) {
			for (int x = x0; x <= x1; x++) {
				if (hollow && x > x0 && x < x1 && y > y0 && y < y1 && z > z0 && z < z1) {
					continue;
				}
				gm->set_cell_item(Vector3i(x, y, z), item, orientation);
				filled++;
			}
		}
	}

	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["from"] = vec3i_to_array(Vector3i(x0, y0, z0));
	out["to"] = vec3i_to_array(Vector3i(x1, y1, z1));
	out["item"] = item;
	out["orientation"] = orientation;
	out["hollow"] = hollow;
	out["filled_count"] = filled;
	out["total_used_cells"] = gm->get_used_cells().size();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_gridmap_clear(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "gridmap.clear", "Requires 'scene_path'.");
	}

	bool has_box = p_args.has("from") || p_args.has("to");
	Vector3i from_c, to_c;
	if (has_box) {
		if (!p_args.has("from") || !p_args.has("to") || !parse_vec3i(p_args["from"], from_c) || !parse_vec3i(p_args["to"], to_c)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "When clearing a box region, both 'from' and 'to' [x, y, z] must be provided.");
		}
	}

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	GridMap *gm = find_gridmap(handle, node_path, err_res);
	if (!gm) {
		return err_res;
	}

	int before = gm->get_used_cells().size();
	if (has_box) {
		int x0 = MIN(from_c.x, to_c.x);
		int y0 = MIN(from_c.y, to_c.y);
		int z0 = MIN(from_c.z, to_c.z);
		int x1 = MAX(from_c.x, to_c.x);
		int y1 = MAX(from_c.y, to_c.y);
		int z1 = MAX(from_c.z, to_c.z);
		for (int y = y0; y <= y1; y++) {
			for (int z = z0; z <= z1; z++) {
				for (int x = x0; x <= x1; x++) {
					gm->set_cell_item(Vector3i(x, y, z), GridMap::INVALID_CELL_ITEM, 0);
				}
			}
		}
	} else {
		gm->clear();
	}

	int after = gm->get_used_cells().size();
	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["cleared_count"] = MAX(0, before - after);
	out["remaining_used_cells"] = after;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_gridmap_get_cells(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "gridmap.get_cells", "Requires 'scene_path'.");
	}

	bool has_box = p_args.has("from") && p_args.has("to");
	Vector3i lo, hi;
	if (has_box) {
		Vector3i a, b;
		if (!parse_vec3i(p_args["from"], a) || !parse_vec3i(p_args["to"], b)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "'from' and 'to' must be [x, y, z].");
		}
		lo = Vector3i(MIN(a.x, b.x), MIN(a.y, b.y), MIN(a.z, b.z));
		hi = Vector3i(MAX(a.x, b.x), MAX(a.y, b.y), MAX(a.z, b.z));
	}

	bool filter_item = p_args.has("item");
	int item_filter_id = filter_item ? (int)p_args["item"] : -1;

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	GridMap *gm = find_gridmap(handle, node_path, err_res);
	if (!gm) {
		return err_res;
	}

	Ref<MeshLibrary> ml = gm->get_mesh_library();
	TypedArray<Vector3i> used = gm->get_used_cells();
	Vector<Vector3i> coords;
	coords.reserve(used.size());
	for (int i = 0; i < used.size(); i++) {
		Vector3i c = used[i];
		if (has_box && (c.x < lo.x || c.x > hi.x || c.y < lo.y || c.y > hi.y || c.z < lo.z || c.z > hi.z)) {
			continue;
		}
		if (filter_item && gm->get_cell_item(c) != item_filter_id) {
			continue;
		}
		coords.push_back(c);
	}

	std::sort(coords.ptrw(), coords.ptrw() + coords.size(), [](const Vector3i &a, const Vector3i &b) {
		if (a.y != b.y) {
			return a.y < b.y;
		}
		if (a.z != b.z) {
			return a.z < b.z;
		}
		return a.x < b.x;
	});

	Array cells_out;
	for (const Vector3i &c : coords) {
		int item = gm->get_cell_item(c);
		int orient = gm->get_cell_item_orientation(c);
		Dictionary entry;
		entry["pos"] = vec3i_to_array(c);
		entry["item"] = item;
		if (ml.is_valid() && ml->has_item(item)) {
			entry["item_name"] = ml->get_item_name(item);
		}
		entry["orientation"] = orient;
		cells_out.push_back(entry);
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["count"] = cells_out.size();
	out["cells"] = cells_out;
	return AuthoringOpResult::success(out);
}

} // namespace GridMapServiceInternal

Vector<AuthoringCommandSpec> GridMapService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	Dictionary vec3i_schema = array_prop(integer_prop(), "3D integer cell coordinate [x, y, z].");

	// 1. gridmap.set_cells
	{
		AuthoringCommandSpec s;
		s.cmd = "gridmap.set_cells";
		s.summary = "Set cells on a GridMap node inside a .tscn declaratively (no manual octant bit-packing).";
		s.mutates_project = true;
		Dictionary cell_props;
		cell_props["pos"] = vec3i_schema;
		cell_props["item"] = any_prop("MeshLibrary item ID (int, -1 to clear) or item name.");
		cell_props["item_name"] = string_prop("MeshLibrary item name (resolved via MeshLibrary::find_item_by_name).");
		cell_props["orientation"] = integer_prop("Orthogonal rotation index 0..23 (default 0).");
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the GridMap inside the scene (default '.').");
		props["cells"] = array_prop(object(cell_props, req("pos")), "List of 3D cells to place or clear (optional if 'cells_flat' is provided).");
		props["cells_flat"] = array_prop(integer_prop(), "Optional flat packed integer array of 3D cells [x, y, z, item, orientation, ...] (stride 5).");
		props["mesh_library_path"] = string_prop("Optional MeshLibrary .tres path to assign to the GridMap.");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 2. gridmap.fill_box
	{
		AuthoringCommandSpec s;
		s.cmd = "gridmap.fill_box";
		s.summary = "Fill an axis-aligned 3D integer box (solid or hollow) on a GridMap node inside a .tscn.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the GridMap (default '.').");
		props["from"] = vec3i_schema;
		props["to"] = vec3i_schema;
		props["item"] = any_prop("MeshLibrary item ID (int, -1 to clear) or item name.");
		props["item_name"] = string_prop("MeshLibrary item name.");
		props["orientation"] = integer_prop("Orthogonal rotation index 0..23 (default 0).");
		props["hollow"] = boolean_prop("Fill only the outer 6 faces of the box (default false).");
		props["mesh_library_path"] = string_prop("Optional MeshLibrary .tres path to assign to the GridMap.");
		s.args_schema = object(props, req("scene_path", "from", "to"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 3. gridmap.clear
	{
		AuthoringCommandSpec s;
		s.cmd = "gridmap.clear";
		s.summary = "Clear all cells (or a 3D box region) on a GridMap node inside a .tscn.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the GridMap (default '.').");
		props["from"] = vec3i_schema;
		props["to"] = vec3i_schema;
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 4. gridmap.get_cells
	{
		AuthoringCommandSpec s;
		s.cmd = "gridmap.get_cells";
		s.summary = "Decode bit-packed GridMap octants into clean JSON cell records.";
		s.mutates_project = false;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the GridMap (default '.').");
		props["from"] = vec3i_schema;
		props["to"] = vec3i_schema;
		props["item"] = integer_prop("Optional item ID filter.");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult GridMapService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace GridMapServiceInternal;

	if (p_cmd == "gridmap.set_cells") {
		return cmd_gridmap_set_cells(p_args, p_ctx);
	} else if (p_cmd == "gridmap.fill_box") {
		return cmd_gridmap_fill_box(p_args, p_ctx);
	} else if (p_cmd == "gridmap.clear") {
		return cmd_gridmap_clear(p_args, p_ctx);
	} else if (p_cmd == "gridmap.get_cells") {
		return cmd_gridmap_get_cells(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("GridMapService does not handle command '%s'.", p_cmd));
}

void register_gridmap_service() {
	AuthoringServiceRegistry::register_service(memnew(GridMapService));
}
