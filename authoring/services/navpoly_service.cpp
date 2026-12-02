/**************************************************************************/
/*  navpoly_service.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "navpoly_service.h"

#include "authoring/core/authoring_session.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/math/geometry_2d.h"
#include "scene/2d/navigation/navigation_region_2d.h"
#include "scene/main/node.h"
#include "scene/resources/2d/navigation_mesh_source_geometry_data_2d.h"
#include "scene/resources/2d/navigation_polygon.h"
#include "scene/resources/packed_scene.h"
#include "servers/navigation_2d/navigation_server_2d.h"

namespace NavPolyServiceInternal {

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

static bool parse_vec2(const Variant &p_val, Vector2 &r_out) {
	if (p_val.get_type() == Variant::VECTOR2) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::VECTOR2I) {
		Vector2i v = p_val;
		r_out = Vector2(v.x, v.y);
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 2) {
			r_out = Vector2((real_t)(double)arr[0], (real_t)(double)arr[1]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y")) {
			r_out = Vector2((real_t)(double)d["x"], (real_t)(double)d["y"]);
			return true;
		}
	}
	return false;
}

static Array vec2_to_array(const Vector2 &p_v) {
	Array a;
	a.push_back(p_v.x);
	a.push_back(p_v.y);
	return a;
}

static bool parse_outline(const Variant &p_val, Vector<Vector2> &r_pts) {
	if (p_val.get_type() != Variant::ARRAY) {
		return false;
	}
	Array arr = p_val;
	r_pts.clear();
	for (int i = 0; i < arr.size(); i++) {
		Vector2 pt;
		if (!parse_vec2(arr[i], pt)) {
			return false;
		}
		r_pts.push_back(pt);
	}
	return r_pts.size() >= 3;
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

struct NavPolyTarget {
	bool is_scene = false;
	String res_path;
	String abs_path;
	String node_path;
	Node *scene_root = nullptr;
	bool owned_by_session = false;
	NavigationRegion2D *region = nullptr;
	Ref<NavigationPolygon> nav_poly;
	bool newly_created_resource = false;

	void release() {
		if (scene_root && !owned_by_session) {
			memdelete(scene_root);
		}
		scene_root = nullptr;
		region = nullptr;
		nav_poly.unref();
	}

	~NavPolyTarget() {
		release();
	}
};

static bool open_navpoly_target(AuthoringContext &p_ctx, const Dictionary &p_args, bool p_create_if_missing, NavPolyTarget &r_target, AuthoringOpResult &r_err) {
	String scene_path = p_args.get("scene_path", "");
	String res_path_arg = p_args.get("resource_path", p_args.get("path", ""));

	if (!scene_path.is_empty()) {
		r_target.is_scene = true;
		r_target.res_path = resolve_res_path(p_ctx, scene_path);
		r_target.abs_path = resolve_abs_path(p_ctx, scene_path);
		r_target.node_path = p_args.get("node_path", ".");

		if (p_ctx.session && p_ctx.session->has_open_scene(r_target.res_path)) {
			r_target.scene_root = p_ctx.session->get_open_scene(r_target.res_path);
			r_target.owned_by_session = true;
		} else {
			if (!FileAccess::exists(r_target.abs_path) && !ResourceLoader::exists(r_target.res_path)) {
				r_err = AuthoringOpResult::failure("SCENE_NOT_FOUND", scene_path, vformat("Scene file not found: %s", scene_path));
				return false;
			}
			Ref<PackedScene> ps = ResourceLoader::load(r_target.res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
			if (ps.is_null()) {
				r_err = AuthoringOpResult::failure("SCENE_LOAD_FAILED", scene_path, vformat("Failed to load PackedScene: %s", scene_path));
				return false;
			}
			r_target.scene_root = ps->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
			r_target.owned_by_session = false;
		}

		if (!r_target.scene_root) {
			r_err = AuthoringOpResult::failure("SCENE_INSTANTIATE_FAILED", scene_path, "Failed to instantiate scene.");
			return false;
		}

		Node *node = resolve_node_in_scene(r_target.scene_root, r_target.node_path);
		if (!node) {
			r_err = AuthoringOpResult::failure("NODE_NOT_FOUND", r_target.node_path, vformat("Node not found in scene '%s': %s", r_target.res_path, r_target.node_path));
			return false;
		}
		r_target.region = Object::cast_to<NavigationRegion2D>(node);
		if (!r_target.region) {
			r_err = AuthoringOpResult::failure("INVALID_NODE_TYPE", r_target.node_path, vformat("Node '%s' is '%s', expected NavigationRegion2D.", r_target.node_path, node->get_class()));
			return false;
		}

		r_target.nav_poly = r_target.region->get_navigation_polygon();
		if (r_target.nav_poly.is_null()) {
			if (p_create_if_missing) {
				r_target.nav_poly.instantiate();
				r_target.region->set_navigation_polygon(r_target.nav_poly);
			} else {
				r_err = AuthoringOpResult::failure("MISSING_NAVPOLY", r_target.node_path, "NavigationRegion2D has no NavigationPolygon assigned.");
				return false;
			}
		}
		return true;
	}

	if (!res_path_arg.is_empty()) {
		r_target.is_scene = false;
		r_target.res_path = resolve_res_path(p_ctx, res_path_arg);
		r_target.abs_path = resolve_abs_path(p_ctx, res_path_arg);

		if (FileAccess::exists(r_target.abs_path) || ResourceLoader::exists(r_target.res_path)) {
			Ref<Resource> res = ResourceLoader::load(r_target.res_path, "NavigationPolygon", ResourceFormatLoader::CACHE_MODE_REPLACE);
			r_target.nav_poly = res;
			if (r_target.nav_poly.is_null()) {
				r_err = AuthoringOpResult::failure("INVALID_RESOURCE_TYPE", res_path_arg, vformat("Resource is not a NavigationPolygon: %s", res_path_arg));
				return false;
			}
		} else if (p_create_if_missing) {
			r_target.nav_poly.instantiate();
			r_target.newly_created_resource = true;
		} else {
			r_err = AuthoringOpResult::failure("RESOURCE_NOT_FOUND", res_path_arg, vformat("NavigationPolygon file not found: %s", res_path_arg));
			return false;
		}
		return true;
	}

	r_err = AuthoringOpResult::failure("INVALID_ARGS", "navpoly", "Specify either 'scene_path' (+ 'node_path') for a NavigationRegion2D or 'resource_path' for a standalone .tres NavigationPolygon.");
	return false;
}

static Error save_navpoly_target(AuthoringContext &p_ctx, NavPolyTarget &p_target) {
	if (p_ctx.dry_run) {
		return OK;
	}

	if (p_target.is_scene) {
		record_dir_chain(p_ctx, p_target.abs_path.get_base_dir());
		if (p_ctx.session) {
			p_ctx.session->transaction().record_file_mutation(p_target.abs_path);
			p_ctx.session->transaction().record_resource_cache_touch(p_target.res_path);
		}
		// If the NavigationPolygon is an external resource saved to its own .tres, save it too!
		String ext_poly_path = p_target.nav_poly->get_path();
		if (!ext_poly_path.is_empty() && !ext_poly_path.contains("::") && ext_poly_path != p_target.res_path) {
			String ext_abs = resolve_abs_path(p_ctx, ext_poly_path);
			if (p_ctx.session) {
				p_ctx.session->transaction().record_file_mutation(ext_abs);
				p_ctx.session->transaction().record_resource_cache_touch(ext_poly_path);
			}
			ResourceSaver::save(p_target.nav_poly, ext_poly_path);
		}

		Ref<PackedScene> packed;
		packed.instantiate();
		Error err = packed->pack(p_target.scene_root);
		if (err != OK) {
			return err;
		}
		err = ResourceSaver::save(packed, p_target.res_path);
		if (err == OK && p_ctx.session && p_target.owned_by_session) {
			p_ctx.session->mark_scene_dirty(p_target.res_path, false);
		}
		return err;
	}

	record_dir_chain(p_ctx, p_target.abs_path.get_base_dir());
	if (p_ctx.session) {
		if (p_target.newly_created_resource) {
			p_ctx.session->transaction().record_file_creation(p_target.abs_path);
		} else {
			p_ctx.session->transaction().record_file_mutation(p_target.abs_path);
		}
		p_ctx.session->transaction().record_resource_cache_touch(p_target.res_path);
	}
	Error err = ResourceSaver::save(p_target.nav_poly, p_target.res_path);
	if (err == OK) {
		p_target.nav_poly->set_path(p_target.res_path, true);
	}
	return err;
}

static Dictionary serialize_navpoly(const Ref<NavigationPolygon> &p_poly, const NavPolyTarget &p_target) {
	Dictionary out;
	if (p_target.is_scene) {
		out["scene_path"] = p_target.res_path;
		out["node_path"] = p_target.node_path;
	} else {
		out["resource_path"] = p_target.res_path;
	}

	Vector<Vector2> verts = p_poly->get_vertices();
	Array verts_arr;
	for (int i = 0; i < verts.size(); i++) {
		verts_arr.push_back(vec2_to_array(verts[i]));
	}

	Array polys_arr;
	int poly_count = p_poly->get_polygon_count();
	for (int i = 0; i < poly_count; i++) {
		Vector<int> poly = p_poly->get_polygon(i);
		Array p_arr;
		for (int j = 0; j < poly.size(); j++) {
			p_arr.push_back(poly[j]);
		}
		polys_arr.push_back(p_arr);
	}

	Array outlines_arr;
	int outline_count = p_poly->get_outline_count();
	for (int i = 0; i < outline_count; i++) {
		Vector<Vector2> ol = p_poly->get_outline(i);
		Array ol_arr;
		for (int j = 0; j < ol.size(); j++) {
			ol_arr.push_back(vec2_to_array(ol[j]));
		}
		outlines_arr.push_back(ol_arr);
	}

	out["outline_count"] = outline_count;
	out["vertex_count"] = verts.size();
	out["polygon_count"] = poly_count;
	out["agent_radius"] = p_poly->get_agent_radius();
	out["cell_size"] = p_poly->get_cell_size();
	out["outlines"] = outlines_arr;
	out["vertices"] = verts_arr;
	out["polygons"] = polys_arr;
	return out;
}

static AuthoringOpResult cmd_navpoly_set_outlines(const Dictionary &p_args, AuthoringContext &p_ctx) {
#ifdef NAVIGATION_2D_DISABLED
	return AuthoringOpResult::failure("UNSUPPORTED", "navpoly.set_outlines", "2D navigation is disabled in this build.");
#else
	if (!p_args.has("outlines") || p_args["outlines"].get_type() != Variant::ARRAY) {
		return AuthoringOpResult::failure("INVALID_ARGS", "navpoly.set_outlines", "Missing required 'outlines' array ([[[x,y], ...], ...]).");
	}

	Vector<Vector<Vector2>> parsed_outlines;
	Array outlines_arg = p_args["outlines"];
	for (int i = 0; i < outlines_arg.size(); i++) {
		Vector<Vector2> pts;
		if (!parse_outline(outlines_arg[i], pts)) {
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("outlines[%d]", i), "Each outline must be an array of at least 3 [x, y] points.");
		}
		parsed_outlines.push_back(pts);
	}

	Vector<Vector<Vector2>> parsed_obstructions;
	if (p_args.has("obstruction_outlines") && p_args["obstruction_outlines"].get_type() == Variant::ARRAY) {
		Array obs_arg = p_args["obstruction_outlines"];
		for (int i = 0; i < obs_arg.size(); i++) {
			Vector<Vector2> pts;
			if (!parse_outline(obs_arg[i], pts)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("obstruction_outlines[%d]", i), "Each obstruction outline must have at least 3 [x, y] points.");
			}
			parsed_obstructions.push_back(pts);
		}
	}

	NavPolyTarget target;
	AuthoringOpResult err_res;
	if (!open_navpoly_target(p_ctx, p_args, true, target, err_res)) {
		return err_res;
	}

	Ref<NavigationPolygon> nav_poly = target.nav_poly;
	if (p_args.has("agent_radius")) {
		nav_poly->set_agent_radius((real_t)(double)p_args["agent_radius"]);
	}
	if (p_args.has("cell_size")) {
		nav_poly->set_cell_size((real_t)(double)p_args["cell_size"]);
	}
	if (p_args.has("border_size")) {
		nav_poly->set_border_size((real_t)(double)p_args["border_size"]);
	}
	if (p_args.has("partition_type")) {
		String pt = String(p_args["partition_type"]).to_lower().strip_edges();
		if (pt == "convex_partition" || pt == "convex") {
			nav_poly->set_sample_partition_type(NavigationPolygon::SAMPLE_PARTITION_CONVEX_PARTITION);
		} else if (pt == "triangulate") {
			nav_poly->set_sample_partition_type(NavigationPolygon::SAMPLE_PARTITION_TRIANGULATE);
		} else {
			return AuthoringOpResult::failure("INVALID_ARGS", "partition_type", "Expected 'convex_partition' or 'triangulate'.");
		}
	}

	nav_poly->clear();
	for (int i = 0; i < parsed_outlines.size(); i++) {
		nav_poly->add_outline(parsed_outlines[i]);
	}

	String bake_mode = String(p_args.get("bake_mode", "auto")).to_lower().strip_edges();
	if (bake_mode != "auto" && bake_mode != "make_polygons" && bake_mode != "server_bake") {
		return AuthoringOpResult::failure("INVALID_ARGS", "bake_mode", "Expected 'auto', 'make_polygons', or 'server_bake'.");
	}

	String method_used = "make_polygons_from_outlines";
	if (bake_mode == "make_polygons") {
#ifndef DISABLE_DEPRECATED
		nav_poly->make_polygons_from_outlines();
#endif
	} else {
		NavigationServer2D *ns2d = NavigationServer2D::get_singleton();
		if (ns2d) {
			Ref<NavigationMeshSourceGeometryData2D> source_geom;
			source_geom.instantiate();

			// Classify outer rings vs nested holes by point-in-polygon containment parity.
			for (int i = 0; i < parsed_outlines.size(); i++) {
				int depth = 0;
				const Vector2 &test_pt = parsed_outlines[i][0];
				for (int j = 0; j < parsed_outlines.size(); j++) {
					if (i == j) {
						continue;
					}
					if (Geometry2D::is_point_in_polygon(test_pt, parsed_outlines[j])) {
						depth++;
					}
				}
				if ((depth % 2) == 0) {
					source_geom->_add_traversable_outline(parsed_outlines[i]);
				} else {
					source_geom->_add_obstruction_outline(parsed_outlines[i]);
				}
			}
			for (int i = 0; i < parsed_obstructions.size(); i++) {
				source_geom->_add_obstruction_outline(parsed_obstructions[i]);
			}

			ns2d->bake_from_source_geometry_data(nav_poly, source_geom);
			method_used = "bake_from_source_geometry_data";

			// If auto mode produced 0 polygons (e.g. default agent_radius larger than tiny test polygon), fall back cleanly.
#ifndef DISABLE_DEPRECATED
			if (bake_mode == "auto" && nav_poly->get_polygon_count() == 0 && !p_args.has("agent_radius") && parsed_outlines.size() > 0 && parsed_obstructions.is_empty()) {
				nav_poly->make_polygons_from_outlines();
				method_used = "make_polygons_from_outlines";
			}
#endif
		} else {
#ifndef DISABLE_DEPRECATED
			nav_poly->make_polygons_from_outlines();
#endif
		}
	}

	Error err = save_navpoly_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save NavigationPolygon target (err=%d).", (int)err));
	}

	Dictionary out = serialize_navpoly(nav_poly, target);
	out["bake_method"] = method_used;
	return AuthoringOpResult::success(out);
#endif
}

static AuthoringOpResult cmd_navpoly_get_polygons(const Dictionary &p_args, AuthoringContext &p_ctx) {
#ifdef NAVIGATION_2D_DISABLED
	return AuthoringOpResult::failure("UNSUPPORTED", "navpoly.get_polygons", "2D navigation is disabled in this build.");
#else
	NavPolyTarget target;
	AuthoringOpResult err_res;
	if (!open_navpoly_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	return AuthoringOpResult::success(serialize_navpoly(target.nav_poly, target));
#endif
}

static AuthoringOpResult cmd_navpoly_clear(const Dictionary &p_args, AuthoringContext &p_ctx) {
#ifdef NAVIGATION_2D_DISABLED
	return AuthoringOpResult::failure("UNSUPPORTED", "navpoly.clear", "2D navigation is disabled in this build.");
#else
	NavPolyTarget target;
	AuthoringOpResult err_res;
	if (!open_navpoly_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	target.nav_poly->clear();
	Error err = save_navpoly_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save NavigationPolygon target (err=%d).", (int)err));
	}

	Dictionary out = serialize_navpoly(target.nav_poly, target);
	out["cleared"] = true;
	return AuthoringOpResult::success(out);
#endif
}

} // namespace NavPolyServiceInternal

Vector<AuthoringCommandSpec> NavPolyService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	Dictionary vec2_schema = array_prop(number_prop(), "2D point [x, y].");
	Dictionary ring_schema = array_prop(vec2_schema, "Closed polygon ring [[x, y], ...].");

	// 1. navpoly.set_outlines
	{
		AuthoringCommandSpec s;
		s.cmd = "navpoly.set_outlines";
		s.summary = "Set declarative 2D navigation polygon outlines (outer rings + holes/obstructions) and bake polygons on a NavigationRegion2D or .tres.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing a NavigationRegion2D.");
		props["node_path"] = string_prop("Node path to the NavigationRegion2D inside the scene (default '.').");
		props["resource_path"] = string_prop("Standalone res:// path to a NavigationPolygon .tres (alternative to scene_path).");
		props["outlines"] = array_prop(ring_schema, "Polygon outlines [[[x,y], ...], ...] (outer rings and nested holes).");
		props["obstruction_outlines"] = array_prop(ring_schema, "Optional explicit obstruction polygons to carve out.");
		props["agent_radius"] = number_prop("Navigation agent radius for offset baking.");
		props["cell_size"] = number_prop("Rasterization cell size.");
		props["border_size"] = number_prop("Border size around baking rect.");
		Array part_types;
		part_types.push_back("convex_partition");
		part_types.push_back("triangulate");
		props["partition_type"] = string_prop("Polygon partition type.", part_types);
		Array bake_modes;
		bake_modes.push_back("auto");
		bake_modes.push_back("make_polygons");
		bake_modes.push_back("server_bake");
		props["bake_mode"] = string_prop("Baking mode (default auto).", bake_modes);
		s.args_schema = object(props, req("outlines"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 2. navpoly.get_polygons
	{
		AuthoringCommandSpec s;
		s.cmd = "navpoly.get_polygons";
		s.summary = "Inspect outlines, vertices, and baked convex/triangulated polygons of a NavigationPolygon.";
		s.mutates_project = false;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing a NavigationRegion2D.");
		props["node_path"] = string_prop("Node path to the NavigationRegion2D (default '.').");
		props["resource_path"] = string_prop("Standalone res:// path to a NavigationPolygon .tres.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 3. navpoly.clear
	{
		AuthoringCommandSpec s;
		s.cmd = "navpoly.clear";
		s.summary = "Clear all outlines, vertices, and baked polygons from a NavigationPolygon.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing a NavigationRegion2D.");
		props["node_path"] = string_prop("Node path to the NavigationRegion2D (default '.').");
		props["resource_path"] = string_prop("Standalone res:// path to a NavigationPolygon .tres.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult NavPolyService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace NavPolyServiceInternal;

	if (p_cmd == "navpoly.set_outlines") {
		return cmd_navpoly_set_outlines(p_args, p_ctx);
	} else if (p_cmd == "navpoly.get_polygons") {
		return cmd_navpoly_get_polygons(p_args, p_ctx);
	} else if (p_cmd == "navpoly.clear") {
		return cmd_navpoly_clear(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("NavPolyService does not handle command '%s'.", p_cmd));
}

void register_navpoly_service() {
	AuthoringServiceRegistry::register_service(memnew(NavPolyService));
}
