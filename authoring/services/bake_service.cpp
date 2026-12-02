/**************************************************************************/
/*  bake_service.cpp                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "bake_service.h"

#include "authoring/core/authoring_session.h"
#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_importer.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/io/resource_uid.h"
#include "core/os/os.h"
#include "core/templates/hash_map.h"
#include "modules/modules_enabled.gen.h"
#include "scene/2d/navigation/navigation_region_2d.h"
#include "scene/3d/gpu_particles_collision_3d.h"
#include "scene/3d/lightmap_gi.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/navigation/navigation_region_3d.h"
#include "scene/3d/occluder_instance_3d.h"
#include "scene/3d/physics/static_body_3d.h"
#include "scene/3d/voxel_gi.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/2d/navigation_mesh_source_geometry_data_2d.h"
#include "scene/resources/2d/navigation_polygon.h"
#include "scene/resources/3d/mesh_library.h"
#include "scene/resources/3d/navigation_mesh_source_geometry_data_3d.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/navigation_mesh.h"
#include "scene/resources/packed_scene.h"
#include "servers/navigation_2d/navigation_server_2d.h"
#include "servers/navigation_3d/navigation_server_3d.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server.h"

namespace bake_svc_detail {

static Dictionary make_bake_timing_dict(uint64_t p_load_usec, uint64_t p_compute_usec, uint64_t p_save_usec, uint64_t p_total_usec) {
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

struct ScopedBakeScene {
	AuthoringContext &ctx;
	String res_path;
	Node *root = nullptr;
	bool owned_by_session = false;
	bool attached_to_tree = false;
	bool prev_editor_hint = false;
	Node::ProcessMode prev_process_mode = Node::PROCESS_MODE_INHERIT;

	explicit ScopedBakeScene(AuthoringContext &p_ctx) :
			ctx(p_ctx) {}

	~ScopedBakeScene() {
		detach_from_tree();
		if (root && !owned_by_session) {
			memdelete(root);
			root = nullptr;
		}
	}

	bool load(const String &p_scene_path, AuthoringOpResult &r_err) {
		res_path = to_res_path_safe(ctx, p_scene_path);
		if (res_path.is_empty()) {
			r_err = AuthoringOpResult::failure("INVALID_ARGS", "scene_path", "scene_path must be non-empty.");
			return false;
		}
		if (ctx.session && ctx.session->has_open_scene(res_path)) {
			root = ctx.session->get_open_scene(res_path);
			owned_by_session = true;
			if (root) {
				if (root->get_scene_file_path().is_empty()) {
					root->set_scene_file_path(res_path);
				}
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
		if (attached_to_tree) {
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

// Standalone fallback for ResourceLoader::import when EditorFileSystem has not been initialized yet.
// Used by LightmapGI::bake() and GPUParticlesCollisionSDF3D EXR baking so reimporting atlas textures works headless.
static thread_local AuthoringContext *s_active_bake_ctx = nullptr;

static Error headless_fallback_resource_import(const String &p_path) {
	if (!ResourceFormatImporter::get_singleton()) {
		return ERR_UNAVAILABLE;
	}
	String import_file = p_path + ".import";
	Ref<ConfigFile> cf;
	cf.instantiate();
	if (FileAccess::exists(import_file)) {
		cf->load(import_file);
	}

	String importer_name = cf->get_value("remap", "importer", "");
	Ref<ResourceImporter> importer;
	if (!importer_name.is_empty()) {
		importer = ResourceFormatImporter::get_singleton()->get_importer_by_name(importer_name);
	}
	if (importer.is_null()) {
		importer = ResourceFormatImporter::get_singleton()->get_importer_by_file(p_path);
	}
	if (importer.is_null()) {
		return ERR_FILE_UNRECOGNIZED;
	}

	// Ensure .godot/imported directory exists.
	String imported_dir = ProjectSettings::get_singleton()->globalize_path(ProjectSettings::get_singleton()->get_imported_files_path());
	if (!DirAccess::dir_exists_absolute(imported_dir)) {
		DirAccess::make_dir_recursive_absolute(imported_dir);
		if (s_active_bake_ctx && s_active_bake_ctx->session) {
			s_active_bake_ctx->session->transaction().record_dir_creation(imported_dir);
		}
	}

	HashMap<StringName, Variant> params;
	List<ResourceImporter::ImportOption> default_opts;
	importer->get_import_options(p_path, &default_opts, 0);
	for (const ResourceImporter::ImportOption &opt : default_opts) {
		params[opt.option.name] = opt.default_value;
	}
	if (cf->has_section("params")) {
		Vector<String> keys = cf->get_section_keys("params");
		for (const String &k : keys) {
			params[k] = cf->get_value("params", k);
		}
	}

	String base_path = ResourceFormatImporter::get_singleton()->get_import_base_path(p_path);
	ResourceUID::ID uid = ResourceUID::INVALID_ID;
	if (cf->has_section_key("remap", "uid")) {
		uid = ResourceUID::get_singleton()->text_to_id(cf->get_value("remap", "uid"));
	}
	if (uid == ResourceUID::INVALID_ID) {
		uid = ResourceUID::get_singleton()->create_id_for_path(p_path);
	}
	if (!ResourceUID::get_singleton()->has_id(uid)) {
		ResourceUID::get_singleton()->add_id(uid, p_path);
	} else {
		ResourceUID::get_singleton()->set_id(uid, p_path);
	}

	if (s_active_bake_ctx) {
		record_file_write(*s_active_bake_ctx, import_file);
	}

	List<String> platform_variants;
	List<String> gen_files;
	Variant metadata;
	Error err = importer->import(uid, p_path, base_path, params, &platform_variants, &gen_files, &metadata);
	if (err != OK) {
		return err;
	}

	String save_ext = importer->get_save_extension();
	String main_dest = save_ext.is_empty() ? String() : (base_path + "." + save_ext);
	if (s_active_bake_ctx && !main_dest.is_empty()) {
		record_file_write(*s_active_bake_ctx, main_dest);
	}

	cf->set_value("remap", "importer", importer->get_importer_name());
	if (!importer->get_resource_type().is_empty()) {
		cf->set_value("remap", "type", importer->get_resource_type());
	}
	cf->set_value("remap", "uid", ResourceUID::get_singleton()->id_to_text(uid));
	if (!main_dest.is_empty()) {
		cf->set_value("remap", "path", main_dest);
	}
	cf->set_value("remap", "valid", true);

	Vector<String> dest_files;
	if (!main_dest.is_empty()) {
		dest_files.push_back(main_dest);
	}
	for (const String &v : platform_variants) {
		String vp = base_path + "." + v + "." + save_ext;
		cf->set_value("remap", "path." + v, vp);
		dest_files.push_back(vp);
		if (s_active_bake_ctx) {
			record_file_write(*s_active_bake_ctx, vp);
		}
	}
	for (const String &gf : gen_files) {
		dest_files.push_back(gf);
		if (s_active_bake_ctx) {
			record_file_write(*s_active_bake_ctx, gf);
		}
	}

	cf->set_value("deps", "source_file", p_path);
	cf->set_value("deps", "dest_files", dest_files);
	if (metadata != Variant()) {
		cf->set_value("remap", "metadata", metadata);
	}

	for (const KeyValue<StringName, Variant> &E : params) {
		cf->set_value("params", String(E.key), E.value);
	}

	return cf->save(import_file);
}

struct ScopedResourceImportHook {
	ResourceLoaderImport prev_hook = nullptr;
	bool installed = false;

	explicit ScopedResourceImportHook(AuthoringContext &p_ctx) {
		s_active_bake_ctx = &p_ctx;
		if (ResourceLoader::import == nullptr) {
			prev_hook = ResourceLoader::import;
			ResourceLoader::import = headless_fallback_resource_import;
			installed = true;
		}
	}

	~ScopedResourceImportHook() {
		if (installed) {
			ResourceLoader::import = prev_hook;
		}
		s_active_bake_ctx = nullptr;
	}
};

// Exact upstream MeshLibraryEditor::_import_scene_parse_node (GUI-free).
static void parse_mesh_library_node(Ref<MeshLibrary> p_library, Node *p_node, bool p_merge, bool p_apply_xforms, Array &r_items_summary) {
	MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(p_node);
	if (!mi) {
		for (int i = 0; i < p_node->get_child_count(); i++) {
			parse_mesh_library_node(p_library, p_node->get_child(i), p_merge, p_apply_xforms, r_items_summary);
		}
		return;
	}

	Ref<Mesh> source_mesh = mi->get_mesh();
	if (source_mesh.is_null()) {
		return;
	}

	int item_id = p_library->find_item_by_name(mi->get_name());
	if (item_id < 0) {
		item_id = p_library->get_last_unused_item_id();
		p_library->create_item(item_id);
		p_library->set_item_name(item_id, mi->get_name());
	}

	Ref<Mesh> item_mesh = source_mesh->duplicate();
	for (int i = 0; i < item_mesh->get_surface_count(); i++) {
		Ref<Material> override_mat = mi->get_surface_override_material(i);
		if (override_mat.is_valid()) {
			item_mesh->surface_set_material(i, override_mat);
		}
	}
	p_library->set_item_mesh(item_id, item_mesh);

	switch (mi->get_cast_shadows_setting()) {
		case GeometryInstance3D::SHADOW_CASTING_SETTING_OFF:
			p_library->set_item_mesh_cast_shadow(item_id, RSE::SHADOW_CASTING_SETTING_OFF);
			break;
		case GeometryInstance3D::SHADOW_CASTING_SETTING_DOUBLE_SIDED:
			p_library->set_item_mesh_cast_shadow(item_id, RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED);
			break;
		case GeometryInstance3D::SHADOW_CASTING_SETTING_SHADOWS_ONLY:
			p_library->set_item_mesh_cast_shadow(item_id, RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY);
			break;
		default:
			p_library->set_item_mesh_cast_shadow(item_id, RSE::SHADOW_CASTING_SETTING_ON);
			break;
	}

	Transform3D item_xform;
	if (p_apply_xforms) {
		item_xform = mi->get_transform();
	}
	p_library->set_item_mesh_transform(item_id, item_xform);

#ifndef PHYSICS_3D_DISABLED
	Vector<MeshLibrary::ShapeData> collisions;
	for (int i = 0; i < mi->get_child_count(); i++) {
		StaticBody3D *sb = Object::cast_to<StaticBody3D>(mi->get_child(i));
		if (!sb) {
			continue;
		}
		List<uint32_t> shape_owners;
		sb->get_shape_owners(&shape_owners);
		for (uint32_t owner_id : shape_owners) {
			if (sb->is_shape_owner_disabled(owner_id)) {
				continue;
			}
			Transform3D shape_xform;
			if (p_apply_xforms) {
				shape_xform = mi->get_transform();
			}
			shape_xform *= sb->get_transform() * sb->shape_owner_get_transform(owner_id);
			for (int k = 0; k < sb->shape_owner_get_shape_count(owner_id); k++) {
				Ref<Shape3D> col_shape = sb->shape_owner_get_shape(owner_id, k);
				if (col_shape.is_null()) {
					continue;
				}
				MeshLibrary::ShapeData sd;
				sd.shape = col_shape;
				sd.local_transform = shape_xform;
				collisions.push_back(sd);
			}
		}
	}
	p_library->set_item_shapes(item_id, collisions);
	int shape_count = collisions.size();
#else
	int shape_count = 0;
#endif

	bool has_navmesh = false;
	for (int i = 0; i < mi->get_child_count(); i++) {
		NavigationRegion3D *nav_reg = Object::cast_to<NavigationRegion3D>(mi->get_child(i));
		if (!nav_reg) {
			continue;
		}
		Ref<NavigationMesh> nav_mesh = nav_reg->get_navigation_mesh();
		if (nav_mesh.is_valid()) {
			p_library->set_item_navigation_mesh(item_id, nav_mesh);
			p_library->set_item_navigation_mesh_transform(item_id, nav_reg->get_transform());
			has_navmesh = true;
			break;
		}
	}

	Dictionary item_info;
	item_info["id"] = item_id;
	item_info["name"] = String(mi->get_name());
	item_info["shape_count"] = shape_count;
	item_info["has_navigation_mesh"] = has_navmesh;
	r_items_summary.push_back(item_info);
}

static String lightmap_bake_error_code(LightmapGI::BakeError p_err) {
	switch (p_err) {
		case LightmapGI::BAKE_ERROR_NO_SCENE_ROOT:
			return "BAKE_ERROR_NO_SCENE_ROOT";
		case LightmapGI::BAKE_ERROR_FOREIGN_DATA:
			return "BAKE_ERROR_FOREIGN_DATA";
		case LightmapGI::BAKE_ERROR_NO_LIGHTMAPPER:
			return "BAKE_ERROR_NO_LIGHTMAPPER";
		case LightmapGI::BAKE_ERROR_NO_SAVE_PATH:
			return "BAKE_ERROR_NO_SAVE_PATH";
		case LightmapGI::BAKE_ERROR_NO_MESHES:
			return "BAKE_ERROR_NO_MESHES";
		case LightmapGI::BAKE_ERROR_MESHES_INVALID:
			return "BAKE_ERROR_MESHES_INVALID";
		case LightmapGI::BAKE_ERROR_CANT_CREATE_IMAGE:
			return "BAKE_ERROR_CANT_CREATE_IMAGE";
		case LightmapGI::BAKE_ERROR_USER_ABORTED:
			return "BAKE_ERROR_USER_ABORTED";
		case LightmapGI::BAKE_ERROR_TEXTURE_SIZE_TOO_SMALL:
			return "BAKE_ERROR_TEXTURE_SIZE_TOO_SMALL";
		case LightmapGI::BAKE_ERROR_LIGHTMAP_TOO_SMALL:
			return "BAKE_ERROR_LIGHTMAP_TOO_SMALL";
		case LightmapGI::BAKE_ERROR_ATLAS_TOO_SMALL:
			return "BAKE_ERROR_ATLAS_TOO_SMALL";
		case LightmapGI::BAKE_ERROR_TEXTURE_EXCEEDS_DEVICE_LIMIT:
			return "BAKE_ERROR_TEXTURE_EXCEEDS_DEVICE_LIMIT";
		default:
			return "BAKE_ERROR_UNKNOWN";
	}
}

static String lightmap_bake_error_message(LightmapGI::BakeError p_err) {
	switch (p_err) {
		case LightmapGI::BAKE_ERROR_NO_SCENE_ROOT:
			return "No scene root found for LightmapGI baking.";
		case LightmapGI::BAKE_ERROR_FOREIGN_DATA:
			return "LightmapGI data is not local to the scene.";
		case LightmapGI::BAKE_ERROR_NO_LIGHTMAPPER:
			return "LightmapperRD unavailable (requires GPU rendering driver and lightmapper_rd module).";
		case LightmapGI::BAKE_ERROR_NO_SAVE_PATH:
			return "Could not determine output .lmbake save path.";
		case LightmapGI::BAKE_ERROR_NO_MESHES:
			return "No static GI meshes with UV2 and normals found to bake.";
		case LightmapGI::BAKE_ERROR_MESHES_INVALID:
			return "One or more meshes failed lightmap pre-bake validation.";
		case LightmapGI::BAKE_ERROR_CANT_CREATE_IMAGE:
			return "Failed to create or save lightmap atlas images.";
		case LightmapGI::BAKE_ERROR_TEXTURE_SIZE_TOO_SMALL:
			return "Maximum texture size is too small for lightmap atlases.";
		case LightmapGI::BAKE_ERROR_LIGHTMAP_TOO_SMALL:
			return "Computed lightmap size is too small (check lightmap_size_hint and texel_scale).";
		case LightmapGI::BAKE_ERROR_ATLAS_TOO_SMALL:
			return "Failed fitting lightmap image into atlas.";
		case LightmapGI::BAKE_ERROR_TEXTURE_EXCEEDS_DEVICE_LIMIT:
			return "Lightmap images exceed maximum GPU texture size.";
		default:
			return "LightmapGI baking failed.";
	}
}

} // namespace bake_svc_detail

Vector<AuthoringCommandSpec> BakeService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	// 1. bake.navigation_mesh_3d
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.navigation_mesh_3d";
		s.summary = "Parse 3D source geometry and synchronously bake NavigationMesh on a NavigationRegion3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to NavigationRegion3D node.");
		props["output_path"] = string_prop("Optional external res:// path (.tres/.res) to save baked NavigationMesh.");
		props["clear_only"] = boolean_prop("Clear NavigationMesh data instead of baking (default false).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["vertex_count"] = integer_prop();
		res["polygon_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 2. bake.navigation_polygon_2d
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.navigation_polygon_2d";
		s.summary = "Parse 2D source geometry and synchronously bake NavigationPolygon on a NavigationRegion2D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to NavigationRegion2D node.");
		props["output_path"] = string_prop("Optional external res:// path (.tres/.res) to save baked NavigationPolygon.");
		props["clear_only"] = boolean_prop("Clear NavigationPolygon data instead of baking (default false).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["vertex_count"] = integer_prop();
		res["polygon_count"] = integer_prop();
		res["outline_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 3. bake.occluder_3d
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.occluder_3d";
		s.summary = "Bake scene meshes into an ArrayOccluder3D (.occ) via OccluderInstance3D::bake_scene.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to OccluderInstance3D node.");
		props["output_path"] = string_prop("Optional .occ output res:// path (default: <scene_basename>.occ).");
		props["from_node_path"] = string_prop("Optional root subtree node path to bake from (default: parent or self).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["vertex_count"] = integer_prop();
		res["index_count"] = integer_prop();
		res["triangle_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 4. bake.voxel_gi
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.voxel_gi";
		s.summary = "Bake a VoxelGI node and save its VoxelGIData resource (.res).";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to VoxelGI node.");
		props["output_path"] = string_prop("Optional .res output res:// path for VoxelGIData.");
		props["from_node_path"] = string_prop("Optional subtree node path to bake from (default: parent).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["estimated_cell_size"] = array_prop(integer_prop());
		res["octree_bytes"] = integer_prop();
		res["data_bytes"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 5. bake.lightmap_gi
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.lightmap_gi";
		s.summary = "Bake LightmapGI lightmaps using LightmapperRD on windowless offscreen GPU and save .lmbake + atlases.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to LightmapGI node.");
		props["output_path"] = string_prop("Optional .lmbake output res:// path (default: <scene_basename>.lmbake).");
		props["from_node_path"] = string_prop("Optional subtree root node path to bake from (default: parent or self).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["user_count"] = integer_prop();
		res["texture_count"] = integer_prop();
		res["probe_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		s.requires_gpu = true;
		specs.push_back(s);
	}

	// 6. bake.particles_sdf_3d
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.particles_sdf_3d";
		s.summary = "Bake GPUParticlesCollisionSDF3D signed distance field into an ImageTexture3D (.res/.tres) or .exr.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to GPUParticlesCollisionSDF3D node.");
		props["output_path"] = string_prop("Optional output res:// path (.res/.tres for ImageTexture3D or .exr).");
		props["save_scene"] = boolean_prop("Persist scene after baking (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["output_path"] = string_prop();
		res["width"] = integer_prop();
		res["height"] = integer_prop();
		res["depth"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 7. bake.mesh_library
	{
		AuthoringCommandSpec s;
		s.cmd = "bake.mesh_library";
		s.summary = "Convert a 3D scene of MeshInstance3D nodes (plus StaticBody3D collisions and NavigationRegion3D navmeshes) into a saved MeshLibrary .tres/.res.";
		Dictionary props;
		props["scene_path"] = string_prop("Source 3D scene res:// path.");
		props["output_path"] = string_prop("Output MeshLibrary res:// path (.tres/.res/.meshlib).");
		props["merge"] = boolean_prop("Merge into existing MeshLibrary at output_path if present (default false).");
		props["apply_transforms"] = boolean_prop("Bake MeshInstance3D transforms into library item transforms (default false).");
		s.args_schema = object(props, req("scene_path", "output_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["output_path"] = string_prop();
		res["item_count"] = integer_prop();
		res["items"] = array_prop(object());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult BakeService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace bake_svc_detail;
	// 1. bake.navigation_mesh_3d
	if (p_cmd == "bake.navigation_mesh_3d") {
#ifdef NAVIGATION_3D_DISABLED
		return AuthoringOpResult::failure("MODULE_DISABLED", p_cmd, "3D navigation is disabled in this build.");
#else
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		bool clear_only = p_args.get("clear_only", false);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		NavigationRegion3D *region = Object::cast_to<NavigationRegion3D>(edit.find_node(node_path));
		if (!region) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("NavigationRegion3D not found at '%s'.", node_path));
		}

		Ref<NavigationMesh> navmesh = region->get_navigation_mesh();
		if (navmesh.is_null()) {
			navmesh.instantiate();
			region->set_navigation_mesh(navmesh);
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		if (clear_only) {
			navmesh->clear();
		} else {
			if (!NavigationServer3D::get_singleton()) {
				return AuthoringOpResult::failure("SERVER_UNAVAILABLE", p_cmd, "NavigationServer3D singleton is not initialized.");
			}
			Ref<NavigationMeshSourceGeometryData3D> source_geometry;
			source_geometry.instantiate();
			NavigationServer3D::get_singleton()->parse_source_geometry_data(navmesh, source_geometry, region);
			NavigationServer3D::get_singleton()->bake_from_source_geometry_data(navmesh, source_geometry);
		}

		region->set_navigation_mesh(navmesh);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		String saved_path = output_path;
		if (saved_path.is_empty() && navmesh->get_path().is_resource_file()) {
			saved_path = navmesh->get_path();
		}
		if (!saved_path.is_empty()) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, saved_path);
			record_file_write(p_ctx, saved_path);
			Error rerr = ResourceSaver::save(navmesh, saved_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (rerr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", saved_path, vformat("Failed to save NavigationMesh '%s' (err %d).", saved_path, (int)rerr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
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
		out["node_path"] = String(edit.root->get_path_to(region));
		out["output_path"] = saved_path;
		out["vertex_count"] = navmesh->get_vertices().size();
		out["polygon_count"] = navmesh->get_polygon_count();
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
#endif
	}

	// 2. bake.navigation_polygon_2d
	if (p_cmd == "bake.navigation_polygon_2d") {
#ifdef NAVIGATION_2D_DISABLED
		return AuthoringOpResult::failure("MODULE_DISABLED", p_cmd, "2D navigation is disabled in this build.");
#else
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		bool clear_only = p_args.get("clear_only", false);
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		NavigationRegion2D *region = Object::cast_to<NavigationRegion2D>(edit.find_node(node_path));
		if (!region) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("NavigationRegion2D not found at '%s'.", node_path));
		}

		Ref<NavigationPolygon> navpoly = region->get_navigation_polygon();
		if (navpoly.is_null()) {
			navpoly.instantiate();
			region->set_navigation_polygon(navpoly);
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		if (clear_only) {
			navpoly->clear();
		} else {
			if (!NavigationServer2D::get_singleton()) {
				return AuthoringOpResult::failure("SERVER_UNAVAILABLE", p_cmd, "NavigationServer2D singleton is not initialized.");
			}
			Ref<NavigationMeshSourceGeometryData2D> source_geometry;
			source_geometry.instantiate();
			NavigationServer2D::get_singleton()->parse_source_geometry_data(navpoly, source_geometry, region);
			NavigationServer2D::get_singleton()->bake_from_source_geometry_data(navpoly, source_geometry);
		}

		region->set_navigation_polygon(navpoly);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		String saved_path = output_path;
		if (saved_path.is_empty() && navpoly->get_path().is_resource_file()) {
			saved_path = navpoly->get_path();
		}
		if (!saved_path.is_empty()) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, saved_path);
			record_file_write(p_ctx, saved_path);
			Error rerr = ResourceSaver::save(navpoly, saved_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (rerr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", saved_path, vformat("Failed to save NavigationPolygon '%s' (err %d).", saved_path, (int)rerr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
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
		out["node_path"] = String(edit.root->get_path_to(region));
		out["output_path"] = saved_path;
		out["vertex_count"] = navpoly->get_vertices().size();
		out["polygon_count"] = navpoly->get_polygon_count();
		out["outline_count"] = navpoly->get_outline_count();
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
#endif
	}

	// 3. bake.occluder_3d
	if (p_cmd == "bake.occluder_3d") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		String from_node_path = p_args.get("from_node_path", "");
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		OccluderInstance3D *occ = Object::cast_to<OccluderInstance3D>(edit.find_node(node_path));
		if (!occ) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("OccluderInstance3D not found at '%s'.", node_path));
		}

		Node *from_node = nullptr;
		if (!from_node_path.is_empty()) {
			from_node = edit.find_node(from_node_path);
			if (!from_node) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", from_node_path, vformat("from_node_path not found: '%s'.", from_node_path));
			}
		} else {
			from_node = (occ == edit.root) ? (Node *)occ : occ->get_parent();
		}

		if (output_path.is_empty()) {
			if (occ->get_occluder().is_valid() && occ->get_occluder()->get_path().is_resource_file()) {
				output_path = occ->get_occluder()->get_path();
			} else {
				output_path = edit.res_path.get_basename() + ".occ";
			}
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		ensure_parent_dir(p_ctx, output_path);
		record_file_write(p_ctx, output_path);

		OccluderInstance3D::BakeError berr = occ->bake_scene(from_node, output_path);
		if (berr != OccluderInstance3D::BAKE_ERROR_OK) {
			String code = "BAKE_FAILED";
			String msg = "OccluderInstance3D::bake_scene failed.";
			if (berr == OccluderInstance3D::BAKE_ERROR_NO_SAVE_PATH) {
				code = "BAKE_ERROR_NO_SAVE_PATH";
				msg = "Could not determine save path for baked .occ resource.";
			} else if (berr == OccluderInstance3D::BAKE_ERROR_NO_MESHES) {
				code = "BAKE_ERROR_NO_MESHES";
				msg = "No eligible opaque MeshInstance3D nodes found matching bake_mask.";
			} else if (berr == OccluderInstance3D::BAKE_ERROR_CANT_SAVE) {
				code = "BAKE_ERROR_CANT_SAVE";
				msg = vformat("Could not save baked occluder to '%s'.", output_path);
			}
			return AuthoringOpResult::failure(code, node_path, msg);
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		int vert_count = 0;
		int idx_count = 0;
		Ref<Occluder3D> baked_occ = occ->get_occluder();
		if (baked_occ.is_valid()) {
			vert_count = baked_occ->get_vertices().size();
			idx_count = baked_occ->get_indices().size();
		}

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
		out["node_path"] = String(edit.root->get_path_to(occ));
		out["output_path"] = output_path;
		out["vertex_count"] = vert_count;
		out["index_count"] = idx_count;
		out["triangle_count"] = idx_count / 3;
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	// 4. bake.voxel_gi
	if (p_cmd == "bake.voxel_gi") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		String from_node_path = p_args.get("from_node_path", "");
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		VoxelGI *vgi = Object::cast_to<VoxelGI>(edit.find_node(node_path));
		if (!vgi) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("VoxelGI not found at '%s'.", node_path));
		}

		Node *from_node = nullptr;
		if (!from_node_path.is_empty()) {
			from_node = edit.find_node(from_node_path);
			if (!from_node) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", from_node_path, vformat("from_node_path not found: '%s'.", from_node_path));
			}
		} else {
			from_node = (vgi == edit.root) ? (Node *)vgi : vgi->get_parent();
		}

		if (output_path.is_empty()) {
			if (vgi->get_probe_data().is_valid() && vgi->get_probe_data()->get_path().is_resource_file()) {
				output_path = vgi->get_probe_data()->get_path();
			} else {
				output_path = edit.res_path.get_basename() + "." + String(vgi->get_name()) + "_data.res";
			}
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		vgi->bake(from_node, false);

		Ref<VoxelGIData> data = vgi->get_probe_data();
		if (data.is_null()) {
			return AuthoringOpResult::failure("BAKE_FAILED", node_path, "VoxelGI::bake() did not produce VoxelGIData (ensure GI_MODE_STATIC meshes exist inside bounds).");
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		uint64_t save_usec = 0;
		{
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, output_path);
			record_file_write(p_ctx, output_path);
			data->set_path(output_path, true);
			Error rerr = ResourceSaver::save(data, output_path, ResourceSaver::FLAG_CHANGE_PATH);
			if (rerr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save VoxelGIData '%s' (err %d).", output_path, (int)rerr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		if (save_scene) {
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
		}

		Vector3i est = vgi->get_estimated_cell_size();
		Array est_arr;
		est_arr.push_back(est.x);
		est_arr.push_back(est.y);
		est_arr.push_back(est.z);

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(vgi));
		out["output_path"] = output_path;
		out["estimated_cell_size"] = est_arr;
		out["octree_bytes"] = data->get_octree_cells().size();
		out["data_bytes"] = data->get_data_cells().size();
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	// 5. bake.lightmap_gi
	if (p_cmd == "bake.lightmap_gi") {
#ifndef MODULE_LIGHTMAPPER_RD_ENABLED
		return AuthoringOpResult::failure("MODULE_DISABLED", p_cmd, "lightmapper_rd module is disabled in this build.");
#else
		if (!RenderingDevice::get_singleton()) {
			return AuthoringOpResult::failure("GPU_REQUIRED", p_cmd, "LightmapGI baking requires an active GPU RenderingDevice (--rendering-driver vulkan or d3d12).");
		}

		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		String from_node_path = p_args.get("from_node_path", "");
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		LightmapGI *lm = Object::cast_to<LightmapGI>(edit.find_node(node_path));
		if (!lm) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("LightmapGI not found at '%s'.", node_path));
		}

		Node *from_node = nullptr;
		if (!from_node_path.is_empty()) {
			from_node = edit.find_node(from_node_path);
			if (!from_node) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", from_node_path, vformat("from_node_path not found: '%s'.", from_node_path));
			}
		} else {
			from_node = (lm == edit.root) ? (Node *)lm : lm->get_parent();
		}

		if (output_path.is_empty()) {
			if (lm->get_light_data().is_valid() && lm->get_light_data()->get_path().is_resource_file()) {
				output_path = lm->get_light_data()->get_path();
			} else {
				output_path = edit.res_path.get_basename() + ".lmbake";
			}
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		ensure_parent_dir(p_ctx, output_path);
		record_file_write(p_ctx, output_path);
		String base_exr = output_path.get_basename() + ".exr";
		record_file_write(p_ctx, base_exr);
		record_file_write(p_ctx, base_exr + ".import");

		ScopedResourceImportHook import_hook(p_ctx);
		LightmapGI::BakeError berr = lm->bake(from_node, output_path, nullptr, nullptr);
		if (berr != LightmapGI::BAKE_ERROR_OK) {
			return AuthoringOpResult::failure(lightmap_bake_error_code(berr), node_path, lightmap_bake_error_message(berr));
		}
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		Ref<LightmapGIData> data = lm->get_light_data();
		int user_count = data.is_valid() ? data->get_user_count() : 0;
		int tex_count = data.is_valid() ? data->get_lightmap_textures().size() : 0;
		int probe_count = data.is_valid() ? data->get_capture_points().size() : 0;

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
		out["node_path"] = String(edit.root->get_path_to(lm));
		out["output_path"] = output_path;
		out["user_count"] = user_count;
		out["texture_count"] = tex_count;
		out["probe_count"] = probe_count;
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
#endif
	}

	// 6. bake.particles_sdf_3d
	if (p_cmd == "bake.particles_sdf_3d") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		bool save_scene = p_args.get("save_scene", true);

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		GPUParticlesCollisionSDF3D *col_sdf = Object::cast_to<GPUParticlesCollisionSDF3D>(edit.find_node(node_path));
		if (!col_sdf) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("GPUParticlesCollisionSDF3D not found at '%s'.", node_path));
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Ref<Image> bake_img = col_sdf->bake();
		if (bake_img.is_null() || bake_img->is_empty()) {
			return AuthoringOpResult::failure("BAKE_NO_GEOMETRY", node_path, "No visible meshes matching bake_mask detected inside GPUParticlesCollisionSDF3D extents.");
		}

		int depth = MAX(1, (int)bake_img->get_meta("depth", 1));
		int width = bake_img->get_width();
		int slice_height = MAX(1, bake_img->get_height() / depth);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		if (output_path.is_empty()) {
			output_path = edit.res_path.get_basename() + "." + String(col_sdf->get_name()) + "_sdf.res";
		}

		uint64_t save_usec = 0;
		{
			const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
			ensure_parent_dir(p_ctx, output_path);
			record_file_write(p_ctx, output_path);

			if (output_path.get_extension().to_lower() == "exr") {
				Ref<ConfigFile> config;
				config.instantiate();
				String import_path = output_path + ".import";
				if (FileAccess::exists(import_path)) {
					config->load(import_path);
				}
				config->set_value("remap", "importer", "3d_texture");
				config->set_value("remap", "type", "CompressedTexture3D");
				if (!config->has_section_key("params", "compress/mode")) {
					config->set_value("params", "compress/mode", 3);
				}
				config->set_value("params", "compress/channel_pack", 1);
				config->set_value("params", "mipmaps/generate", false);
				config->set_value("params", "slices/horizontal", 1);
				config->set_value("params", "slices/vertical", depth);
				record_file_write(p_ctx, import_path);
				config->save(import_path);

				Error eerr = bake_img->save_exr(output_path, false);
				if (eerr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save SDF EXR '%s' (err %d).", output_path, (int)eerr));
				}

				ScopedResourceImportHook import_hook(p_ctx);
				ResourceLoader::import(output_path);
				Ref<Texture3D> imported = ResourceLoader::load(output_path, "Texture3D");
				if (imported.is_valid()) {
					col_sdf->set_texture(imported);
				}
			} else {
				Vector<Ref<Image>> slices;
				slices.resize(depth);
				for (int z = 0; z < depth; z++) {
					Ref<Image> slice = bake_img->get_region(Rect2i(0, z * slice_height, width, slice_height));
					slices.write[z] = slice;
				}
				Ref<ImageTexture3D> tex3d;
				tex3d.instantiate();
				Error cerr = tex3d->create(bake_img->get_format(), width, slice_height, depth, false, slices);
				if (cerr != OK) {
					return AuthoringOpResult::failure("TEXTURE_CREATE_FAILED", output_path, vformat("ImageTexture3D::create() failed (err %d).", (int)cerr));
				}
				Error rerr = ResourceSaver::save(tex3d, output_path, ResourceSaver::FLAG_CHANGE_PATH);
				if (rerr != OK) {
					return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save ImageTexture3D '%s' (err %d).", output_path, (int)rerr));
				}
				col_sdf->set_texture(tex3d);
			}
			save_usec += OS::get_singleton()->get_ticks_usec() - t_save0;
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
		out["node_path"] = String(edit.root->get_path_to(col_sdf));
		out["output_path"] = output_path;
		out["width"] = width;
		out["height"] = slice_height;
		out["depth"] = depth;
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	// 7. bake.mesh_library
	if (p_cmd == "bake.mesh_library") {
		const uint64_t t_total0 = OS::get_singleton()->get_ticks_usec();
		String scene_path = p_args.get("scene_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		bool merge = p_args.get("merge", false);
		bool apply_xforms = p_args.get("apply_transforms", false);

		if (output_path.is_empty()) {
			return AuthoringOpResult::failure("INVALID_ARGS", "output_path", "output_path must be non-empty.");
		}

		const uint64_t t_load0 = OS::get_singleton()->get_ticks_usec();
		ScopedBakeScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		Ref<MeshLibrary> library;
		if (merge && FileAccess::exists(output_path)) {
			library = ResourceLoader::load(output_path, "MeshLibrary", ResourceFormatLoader::CACHE_MODE_IGNORE);
		}
		if (library.is_null()) {
			library.instantiate();
		}
		if (!merge) {
			library->clear();
		}
		const uint64_t load_usec = OS::get_singleton()->get_ticks_usec() - t_load0;

		const uint64_t t_comp0 = OS::get_singleton()->get_ticks_usec();
		Array items_summary;
		for (int i = 0; i < edit.root->get_child_count(); i++) {
			parse_mesh_library_node(library, edit.root->get_child(i), merge, apply_xforms, items_summary);
		}
		if (items_summary.is_empty()) {
			// Also support a scene whose root itself is a MeshInstance3D.
			parse_mesh_library_node(library, edit.root, merge, apply_xforms, items_summary);
		}

		library->set_meta("_editor_source_scene", edit.res_path);
		const uint64_t compute_usec = OS::get_singleton()->get_ticks_usec() - t_comp0;

		const uint64_t t_save0 = OS::get_singleton()->get_ticks_usec();
		ensure_parent_dir(p_ctx, output_path);
		record_file_write(p_ctx, output_path);
		Error serr = ResourceSaver::save(library, output_path, ResourceSaver::FLAG_CHANGE_PATH);
		if (serr != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save MeshLibrary '%s' (err %d).", output_path, (int)serr));
		}
		const uint64_t save_usec = OS::get_singleton()->get_ticks_usec() - t_save0;

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["output_path"] = output_path;
		out["item_count"] = library->get_item_count();
		out["items"] = items_summary;
		out["timing_usec"] = make_bake_timing_dict(load_usec, compute_usec, save_usec, OS::get_singleton()->get_ticks_usec() - t_total0);
		return AuthoringOpResult::success(out);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("BakeService does not handle command '%s'.", p_cmd));
}

void register_bake_service() {
	AuthoringServiceRegistry::register_service(memnew(BakeService));
}
