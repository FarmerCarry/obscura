/**************************************************************************/
/*  asset_service.cpp                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "asset_service.h"

#include "authoring/core/authoring_host.h"
#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/config/project_settings.h"
#include "core/crypto/crypto_core.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/resource_importer.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/io/resource_uid.h"
#include "core/os/memory.h"
#include "core/templates/hash_set.h"
#include "core/templates/list.h"
#include "core/variant/variant_parser.h"

#include "editor/file_system/editor_file_system.h"
#include "editor/file_system/editor_paths.h"
#include "editor/import/3d/editor_import_collada.h"
#include "editor/import/3d/post_import_plugin_skeleton_renamer.h"
#include "editor/import/3d/post_import_plugin_skeleton_rest_fixer.h"
#include "editor/import/3d/post_import_plugin_skeleton_track_organizer.h"
#include "editor/import/3d/resource_importer_obj.h"
#include "editor/import/3d/resource_importer_scene.h"
#include "editor/import/resource_importer_bitmask.h"
#include "editor/import/resource_importer_bmfont.h"
#include "editor/import/resource_importer_csv_translation.h"
#include "editor/import/resource_importer_dynamic_font.h"
#include "editor/import/resource_importer_image.h"
#include "editor/import/resource_importer_imagefont.h"
#include "editor/import/resource_importer_layered_texture.h"
#include "editor/import/resource_importer_shader_file.h"
#include "editor/import/resource_importer_streamed_texture.h"
#include "editor/import/resource_importer_svg.h"
#include "editor/import/resource_importer_texture.h"
#include "editor/import/resource_importer_texture_atlas.h"
#include "editor/import/resource_importer_wav.h"
#include "editor/settings/editor_settings.h"

#include "scene/resources/atlas_texture.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/sprite_frames.h"

#include <algorithm>

AssetService *AssetService::instance = nullptr;

namespace {

static String normalize_canonical_res_path(const String &p_raw) {
	String s = p_raw.strip_edges().replace_char('\\', '/');
	if (s.begins_with("res://")) {
		String rel = s.substr(6);
		while (rel.begins_with("/")) {
			rel = rel.substr(1);
		}
		rel = rel.simplify_path();
		if (rel == "." || rel.is_empty()) {
			return "res://";
		}
		while (rel.begins_with("/")) {
			rel = rel.substr(1);
		}
		return "res://" + rel;
	}
	return s.simplify_path();
}

static void collect_efs_entries(EditorFileSystemDirectory *p_dir, const String &p_filter_dir, bool p_recursive, const String &p_type_filter, const String &p_ext_filter, bool p_include_unimported, Array &r_out) {
	if (!p_dir) {
		return;
	}
	for (int i = 0; i < p_dir->get_file_count(); i++) {
		const String full_path = p_dir->get_file_path(i);
		const String name = p_dir->get_file(i);
		const String type = p_dir->get_file_type(i);
		const bool import_valid = p_dir->get_file_import_is_valid(i);

		if (!p_include_unimported && ResourceFormatImporter::get_singleton()->recognize_path(full_path) && !FileAccess::exists(full_path + ".import")) {
			continue;
		}
		if (!p_type_filter.is_empty() && type != p_type_filter) {
			continue;
		}
		if (!p_ext_filter.is_empty()) {
			String want = p_ext_filter.trim_prefix(".").to_lower();
			if (name.get_extension().to_lower() != want) {
				continue;
			}
		}

		ResourceUID::ID uid = p_dir->get_file_uid(i);
		Dictionary entry;
		entry["path"] = full_path;
		entry["name"] = name;
		entry["type"] = type;
		entry["uid"] = uid != ResourceUID::INVALID_ID ? ResourceUID::get_singleton()->id_to_text(uid) : String();
		entry["uid_int"] = int64_t(uid);
		entry["import_valid"] = import_valid;
		entry["modified_time"] = int64_t(p_dir->get_file_modified_time(i));
		entry["deps_count"] = p_dir->get_file_deps(i).size();
		r_out.push_back(entry);
	}

	if (p_recursive) {
		for (int i = 0; i < p_dir->get_subdir_count(); i++) {
			collect_efs_entries(p_dir->get_subdir(i), p_filter_dir, true, p_type_filter, p_ext_filter, p_include_unimported, r_out);
		}
	}
}

static int count_efs_files(EditorFileSystemDirectory *p_dir, int &r_imported_count, int &r_uid_count, Array *r_files = nullptr) {
	if (!p_dir) {
		return 0;
	}
	int total = 0;
	for (int i = 0; i < p_dir->get_file_count(); i++) {
		total++;
		const String path = p_dir->get_file_path(i);
		const ResourceUID::ID uid = p_dir->get_file_uid(i);
		const bool is_imported = FileAccess::exists(path + ".import");
		if (is_imported) {
			r_imported_count++;
		}
		if (uid != ResourceUID::INVALID_ID) {
			r_uid_count++;
		}
		if (r_files) {
			Dictionary d;
			d["path"] = path;
			d["type"] = String(p_dir->get_file_type(i));
			d["uid"] = uid != ResourceUID::INVALID_ID ? ResourceUID::get_singleton()->id_to_text(uid) : String();
			d["import_valid"] = p_dir->get_file_import_is_valid(i);
			r_files->push_back(d);
		}
	}
	for (int i = 0; i < p_dir->get_subdir_count(); i++) {
		total += count_efs_files(p_dir->get_subdir(i), r_imported_count, r_uid_count, r_files);
	}
	return total;
}

static bool copy_binary_file(const String &p_src_abs, const String &p_dst_abs, String &r_err) {
	Error err = OK;
	Ref<FileAccess> fr = FileAccess::open(p_src_abs, FileAccess::READ, &err);
	if (err != OK || fr.is_null()) {
		r_err = vformat("Cannot open source file '%s' for reading (err=%d).", p_src_abs, int(err));
		return false;
	}
	uint64_t len = fr->get_length();
	Vector<uint8_t> buf;
	buf.resize(len);
	if (len > 0) {
		fr->get_buffer(buf.ptrw(), len);
	}
	fr.unref();

	Ref<FileAccess> fw = FileAccess::open(p_dst_abs, FileAccess::WRITE, &err);
	if (err != OK || fw.is_null()) {
		r_err = vformat("Cannot open destination file '%s' for writing (err=%d).", p_dst_abs, int(err));
		return false;
	}
	if (len > 0) {
		fw->store_buffer(buf.ptr(), len);
	}
	return true;
}

static void parse_dependency_entry(const String &p_raw, String &r_resolved_path, String &r_uid_str, String &r_type, String &r_fallback_path, bool &r_exists) {
	// Format from ResourceLoader::get_dependencies(path, &deps, true):
	//   "uid://xxx::Type::res://fallback"
	//   "res://path::Type"
	//   "res://path"
	Vector<String> parts = p_raw.split("::");
	String primary = parts.size() >= 1 ? parts[0] : p_raw;
	r_type = parts.size() >= 2 ? parts[1] : String();
	r_fallback_path = parts.size() >= 3 ? parts[2] : String();
	r_uid_str = String();
	r_resolved_path = primary;

	if (primary.begins_with("uid://")) {
		r_uid_str = primary;
		ResourceUID::ID uid = ResourceUID::get_singleton()->text_to_id(primary);
		if (uid != ResourceUID::INVALID_ID && ResourceUID::get_singleton()->has_id(uid)) {
			r_resolved_path = ResourceUID::get_singleton()->get_id_path(uid);
		} else if (!r_fallback_path.is_empty()) {
			r_resolved_path = r_fallback_path;
		}
	} else {
		ResourceUID::ID uid = ResourceLoader::get_resource_uid(primary);
		if (uid != ResourceUID::INVALID_ID) {
			r_uid_str = ResourceUID::get_singleton()->id_to_text(uid);
		}
	}

	r_exists = !r_resolved_path.is_empty() && !r_resolved_path.begins_with("uid://") && FileAccess::exists(r_resolved_path);
}

static bool image_rect_has_opaque_pixel(const Ref<Image> &p_img, const Rect2i &p_rect, float p_alpha_threshold) {
	if (p_img.is_null()) {
		return false;
	}
	int x0 = MAX(0, p_rect.position.x);
	int y0 = MAX(0, p_rect.position.y);
	int x1 = MIN(p_img->get_width(), p_rect.position.x + p_rect.size.x);
	int y1 = MIN(p_img->get_height(), p_rect.position.y + p_rect.size.y);
	for (int y = y0; y < y1; y++) {
		for (int x = x0; x < x1; x++) {
			if (p_img->get_pixel(x, y).a > p_alpha_threshold) {
				return true;
			}
		}
	}
	return false;
}

// Rescued from TextureRegionEditor::_update_autoslice().
static Vector<Rect2i> autoslice_image_alpha(const Ref<Image> &p_img, float p_alpha_threshold, int p_min_size, int p_padding) {
	List<Rect2> rects;
	const int w = p_img->get_width();
	const int h = p_img->get_height();

	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			if (p_img->get_pixel(x, y).a > p_alpha_threshold) {
				bool found = false;
				for (Rect2 &E : rects) {
					Rect2 grown = E.grow(1.5f);
					if (grown.has_point(Point2(x, y))) {
						E.expand_to(Point2(x, y));
						E.expand_to(Point2(x + 1, y + 1));
						x = int(E.position.x + E.size.x) - 1;
						bool merged = true;
						while (merged) {
							merged = false;
							bool queue_erase = false;
							for (List<Rect2>::Element *F = rects.front(); F; F = F->next()) {
								if (queue_erase) {
									rects.erase(F->prev());
									queue_erase = false;
								}
								if (F->get() == E) {
									continue;
								}
								if (E.grow(1.0f).intersects(F->get())) {
									E.expand_to(F->get().position);
									E.expand_to(F->get().position + F->get().size);
									if (F->prev()) {
										F = F->prev();
										rects.erase(F->next());
									} else {
										queue_erase = true;
									}
									merged = true;
								}
							}
							if (queue_erase && rects.front()) {
								rects.erase(rects.front());
							}
						}
						found = true;
						break;
					}
				}
				if (!found) {
					rects.push_back(Rect2(x, y, 1, 1));
				}
			}
		}
	}

	Vector<Rect2i> result;
	for (const Rect2 &r : rects) {
		int rx = MAX(0, int(r.position.x) - p_padding);
		int ry = MAX(0, int(r.position.y) - p_padding);
		int rx2 = MIN(w, int(r.position.x + r.size.x) + p_padding);
		int ry2 = MIN(h, int(r.position.y + r.size.y) + p_padding);
		int rw = rx2 - rx;
		int rh = ry2 - ry;
		if (rw >= p_min_size && rh >= p_min_size) {
			result.push_back(Rect2i(rx, ry, rw, rh));
		}
	}
	return result;
}

} // namespace

AssetService::AssetService() {
	instance = this;
}

AssetService::~AssetService() {
	shutdown();
	if (instance == this) {
		instance = nullptr;
	}
}

void AssetService::shutdown() {
	EditorFileSystem::set_deterministic_uid_generator(nullptr);

	if (owned_efs) {
		memdelete(owned_efs);
		owned_efs = nullptr;
	}

	if (ResourceFormatImporter::get_singleton()) {
		for (const Ref<ResourceImporter> &imp : registered_importers) {
			if (imp.is_valid()) {
				ResourceFormatImporter::get_singleton()->remove_importer(imp);
			}
		}
	}
	registered_importers.clear();

	for (const Ref<EditorSceneFormatImporter> &si : registered_scene_importers) {
		if (si.is_valid()) {
			ResourceImporterScene::remove_scene_importer(si);
		}
	}
	registered_scene_importers.clear();

	for (const Ref<EditorScenePostImportPlugin> &pi : registered_post_importers) {
		if (pi.is_valid()) {
			ResourceImporterScene::remove_post_importer_plugin(pi);
		}
	}
	registered_post_importers.clear();

	if (created_editor_settings && EditorSettings::get_singleton()) {
		EditorSettings::destroy();
		created_editor_settings = false;
	}

	importers_initialized = false;
	initialized_project_root = String();
}

String AssetService::canonicalize_res_path(const String &p_path, const AuthoringContext &p_ctx) {
	if (p_path.is_empty()) {
		return String();
	}
	String path = p_path.strip_edges().replace_char('\\', '/');
	if (path.begins_with("uid://")) {
		ResourceUID::ID id = ResourceUID::get_singleton()->text_to_id(path);
		if (id != ResourceUID::INVALID_ID && ResourceUID::get_singleton()->has_id(id)) {
			path = ResourceUID::get_singleton()->get_id_path(id);
		}
	}
	if (path.begins_with("res://")) {
		return normalize_canonical_res_path(path);
	}
	if (p_ctx.session) {
		String res = p_ctx.session->to_res_path(path);
		if (res.begins_with("res://")) {
			return normalize_canonical_res_path(res);
		}
	}
	if (ProjectSettings::get_singleton()) {
		String loc = ProjectSettings::get_singleton()->localize_path(path);
		if (loc.begins_with("res://")) {
			return normalize_canonical_res_path(loc);
		}
	}
	if (path.is_relative_path()) {
		return normalize_canonical_res_path("res://" + path);
	}
	return normalize_canonical_res_path(path);
}

void AssetService::record_dir_chain_creation(AuthoringTransaction &p_txn, const String &p_dir_path) {
	if (!p_txn.is_active() || p_dir_path.is_empty()) {
		return;
	}
	String abs = p_dir_path;
	if (abs.begins_with("res://") && ProjectSettings::get_singleton()) {
		abs = ProjectSettings::get_singleton()->globalize_path(abs);
	}
	abs = abs.replace_char('\\', '/').simplify_path();
	if (abs.is_empty() || DirAccess::dir_exists_absolute(abs)) {
		return;
	}

	Vector<String> missing_chain;
	String cur = abs;
	while (!cur.is_empty() && !DirAccess::dir_exists_absolute(cur)) {
		missing_chain.push_back(cur);
		String parent = cur.get_base_dir();
		if (parent == cur) {
			break;
		}
		cur = parent;
	}
	for (int i = missing_chain.size() - 1; i >= 0; i--) {
		p_txn.record_dir_creation(missing_chain[i]);
	}
}

ResourceUID::ID AssetService::compute_deterministic_uid(const String &p_res_path) {
	String canonical = p_res_path;
	if (ProjectSettings::get_singleton() && !canonical.begins_with("res://")) {
		canonical = ProjectSettings::get_singleton()->localize_path(canonical);
	}
	canonical = normalize_canonical_res_path(canonical);

	CharString utf8 = canonical.utf8();
	unsigned char hash[32] = {};
	CryptoCore::sha256(reinterpret_cast<const uint8_t *>(utf8.get_data()), utf8.length(), hash);

	uint64_t raw = (uint64_t(hash[0]) << 56) |
			(uint64_t(hash[1]) << 48) |
			(uint64_t(hash[2]) << 40) |
			(uint64_t(hash[3]) << 32) |
			(uint64_t(hash[4]) << 24) |
			(uint64_t(hash[5]) << 16) |
			(uint64_t(hash[6]) << 8) |
			uint64_t(hash[7]);

	int64_t uid = int64_t(raw & 0x7FFFFFFFFFFFFFFFULL);
	if (uid <= 0) {
		uid = 1;
	}

	ResourceUID *ruid = ResourceUID::get_singleton();
	if (ruid) {
		while (ruid->has_id(uid)) {
			String existing = normalize_canonical_res_path(ruid->get_id_path(uid));
			if (existing == canonical || existing.is_empty() || !FileAccess::exists(existing)) {
				break;
			}
			uid = int64_t((uint64_t(uid) + 1ULL) & 0x7FFFFFFFFFFFFFFFULL);
			if (uid <= 0) {
				uid = 1;
			}
		}
	}
	return uid;
}

void AssetService::_ensure_project_data_dirs(const String &p_project_root) {
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	if (da.is_null()) {
		return;
	}
	String data_dir = ProjectSettings::get_singleton()->get_project_data_path();
	if (!da->dir_exists(data_dir)) {
		da->make_dir_recursive(data_dir);
	}
	String gdignore = data_dir.path_join(".gdignore");
	if (!FileAccess::exists(gdignore)) {
		Ref<FileAccess> f = FileAccess::open(gdignore, FileAccess::WRITE);
		if (f.is_valid()) {
			f->store_line("");
		}
	}
	String editor_dir = data_dir.path_join("editor");
	if (!da->dir_exists(editor_dir)) {
		da->make_dir_recursive(editor_dir);
	}
	String imported_dir = ProjectSettings::get_singleton()->get_imported_files_path();
	if (!da->dir_exists(imported_dir)) {
		da->make_dir_recursive(imported_dir);
	}
}

void AssetService::_register_builtin_importers() {
	if (importers_initialized) {
		return;
	}
	importers_initialized = true;

	// Ensure module init callbacks (GLTF, Blend, UFBX, FBX2GLTF, MP3, OggVorbis) have run.
	AuthoringHost::run_init_callbacks();

	ResourceFormatImporter *rfi = ResourceFormatImporter::get_singleton();
	if (!rfi) {
		return;
	}

	auto add_if_missing = [&](const Ref<ResourceImporter> &p_imp) {
		if (p_imp.is_valid() && rfi->get_importer_by_name(p_imp->get_importer_name()).is_null()) {
			rfi->add_importer(p_imp);
			registered_importers.push_back(p_imp);
		}
	};

	{
		Ref<ResourceImporterTexture> import_texture = memnew(ResourceImporterTexture(ResourceImporterTexture::get_singleton() == nullptr));
		add_if_missing(import_texture);

		Ref<ResourceImporterStreamedTexture> import_streamed_texture = memnew(ResourceImporterStreamedTexture(ResourceImporterStreamedTexture::get_singleton() == nullptr));
		add_if_missing(import_streamed_texture);

		Ref<ResourceImporterLayeredTexture> import_cubemap;
		import_cubemap.instantiate();
		import_cubemap->set_mode(ResourceImporterLayeredTexture::MODE_CUBEMAP);
		add_if_missing(import_cubemap);

		Ref<ResourceImporterLayeredTexture> import_array;
		import_array.instantiate();
		import_array->set_mode(ResourceImporterLayeredTexture::MODE_2D_ARRAY);
		add_if_missing(import_array);

		Ref<ResourceImporterLayeredTexture> import_cubemap_array;
		import_cubemap_array.instantiate();
		import_cubemap_array->set_mode(ResourceImporterLayeredTexture::MODE_CUBEMAP_ARRAY);
		add_if_missing(import_cubemap_array);

		Ref<ResourceImporterLayeredTexture> import_3d = memnew(ResourceImporterLayeredTexture(ResourceImporterLayeredTexture::get_singleton() == nullptr));
		import_3d->set_mode(ResourceImporterLayeredTexture::MODE_3D);
		add_if_missing(import_3d);

		Ref<ResourceImporterImage> import_image;
		import_image.instantiate();
		add_if_missing(import_image);

		Ref<ResourceImporterSVG> import_svg;
		import_svg.instantiate();
		add_if_missing(import_svg);

		Ref<ResourceImporterTextureAtlas> import_texture_atlas;
		import_texture_atlas.instantiate();
		add_if_missing(import_texture_atlas);

		Ref<ResourceImporterDynamicFont> import_font_data_dynamic;
		import_font_data_dynamic.instantiate();
		add_if_missing(import_font_data_dynamic);

		Ref<ResourceImporterBMFont> import_font_data_bmfont;
		import_font_data_bmfont.instantiate();
		add_if_missing(import_font_data_bmfont);

		Ref<ResourceImporterImageFont> import_font_data_image;
		import_font_data_image.instantiate();
		add_if_missing(import_font_data_image);

		Ref<ResourceImporterCSVTranslation> import_csv_translation;
		import_csv_translation.instantiate();
		add_if_missing(import_csv_translation);

		Ref<ResourceImporterWAV> import_wav;
		import_wav.instantiate();
		add_if_missing(import_wav);

		Ref<ResourceImporterShaderFile> import_shader_file;
		import_shader_file.instantiate();
		add_if_missing(import_shader_file);

		Ref<ResourceImporterOBJ> import_obj;
		import_obj.instantiate();
		add_if_missing(import_obj);

		Ref<ResourceImporterScene> import_model_as_scene = memnew(ResourceImporterScene("PackedScene"));
		add_if_missing(import_model_as_scene);

		Ref<ResourceImporterScene> import_model_as_animation = memnew(ResourceImporterScene("AnimationLibrary"));
		add_if_missing(import_model_as_animation);

		Ref<ResourceImporterScene> import_scene_as_mesh_library = memnew(ResourceImporterScene("MeshLibrary"));
		add_if_missing(import_scene_as_mesh_library);

		Ref<ResourceImporterScene> import_scene_as_single_mesh = memnew(ResourceImporterScene("ArrayMesh"));
		add_if_missing(import_scene_as_single_mesh);

		Ref<ResourceImporterBitMap> import_bitmap;
		import_bitmap.instantiate();
		add_if_missing(import_bitmap);
	}

	// Register built-in 3D scene format importers (GLTF/Blend/UFBX/FBX2GLTF are registered by AuthoringHost init callbacks).
	{
		Ref<EditorSceneFormatImporterCollada> import_collada;
		import_collada.instantiate();
		ResourceImporterScene::add_scene_importer(import_collada);
		registered_scene_importers.push_back(import_collada);

		Ref<EditorOBJImporter> import_obj2;
		import_obj2.instantiate();
		ResourceImporterScene::add_scene_importer(import_obj2);
		registered_scene_importers.push_back(import_obj2);

		Ref<EditorSceneFormatImporterESCN> import_escn;
		import_escn.instantiate();
		ResourceImporterScene::add_scene_importer(import_escn);
		registered_scene_importers.push_back(import_escn);
	}

	// Register skeleton retargeting post-import plugins for 3D scene imports.
	{
		Ref<PostImportPluginSkeletonRenamer> renamer;
		renamer.instantiate();
		ResourceImporterScene::add_post_importer_plugin(renamer);
		registered_post_importers.push_back(renamer);

		Ref<PostImportPluginSkeletonRestFixer> rest_fixer;
		rest_fixer.instantiate();
		ResourceImporterScene::add_post_importer_plugin(rest_fixer);
		registered_post_importers.push_back(rest_fixer);

		Ref<PostImportPluginSkeletonTrackOrganizer> track_org;
		track_org.instantiate();
		ResourceImporterScene::add_post_importer_plugin(track_org);
		registered_post_importers.push_back(track_org);
	}
}

void AssetService::_ensure_ready_internal(const AuthoringContext &p_ctx, bool p_deterministic_uid) {
	if (!EditorPaths::get_singleton()) {
		EditorPaths::create();
	}
	if (!EditorSettings::get_singleton()) {
		EditorSettings::create();
		created_editor_settings = true;
	}

	String cur_root = p_ctx.project_root;
	if (cur_root.is_empty() && ProjectSettings::get_singleton()) {
		cur_root = ProjectSettings::get_singleton()->get_resource_path();
	}
	_ensure_project_data_dirs(cur_root);
	_register_builtin_importers();

	EditorFileSystem::set_deterministic_uid_generator(p_deterministic_uid ? &AssetService::compute_deterministic_uid : nullptr);

	// If project root changed across session switches, recreate standalone EFS cleanly.
	if (owned_efs && !initialized_project_root.is_empty() && !cur_root.is_empty() && initialized_project_root != cur_root) {
		memdelete(owned_efs);
		owned_efs = nullptr;
	}

	if (!EditorFileSystem::get_singleton()) {
		owned_efs = memnew(EditorFileSystem);
		owned_efs->set_use_threads(false);
		initialized_project_root = cur_root;
	} else {
		EditorFileSystem::get_singleton()->set_use_threads(false);
		if (initialized_project_root.is_empty()) {
			initialized_project_root = cur_root;
		}
	}

	// Load existing uid_cache.bin if present on disk.
	if (ResourceUID::get_singleton() && FileAccess::exists(ResourceUID::get_cache_file())) {
		ResourceUID::get_singleton()->load_from_cache(false);
	}
}

void AssetService::ensure_environment_ready(const AuthoringContext &p_ctx, bool p_deterministic_uid) {
	if (instance) {
		instance->_ensure_ready_internal(p_ctx, p_deterministic_uid);
	}
}

Array AssetService::collect_dependencies_array(const String &p_res_path, bool p_recursive, int *r_broken_count) {
	Array result;
	int broken_count = 0;

	HashSet<String> visited;
	Vector<String> queue;
	queue.push_back(p_res_path);
	visited.insert(p_res_path);

	HashSet<String> emitted_keys;

	int qi = 0;
	while (qi < queue.size()) {
		const String cur = queue[qi++];
		List<String> raw_deps;
		ResourceLoader::get_dependencies(cur, &raw_deps, true);

		for (const String &raw : raw_deps) {
			String resolved;
			String uid_str;
			String type;
			String fallback;
			bool exists = false;
			parse_dependency_entry(raw, resolved, uid_str, type, fallback, exists);

			String dedup_key = resolved + "|" + uid_str + "|" + fallback;
			if (!emitted_keys.has(dedup_key)) {
				emitted_keys.insert(dedup_key);

				Dictionary dep;
				dep["path"] = resolved;
				dep["uid"] = uid_str;
				dep["type"] = type;
				if (!fallback.is_empty()) {
					dep["fallback_path"] = fallback;
				}
				dep["source"] = cur;
				dep["exists"] = exists;
				dep["broken"] = !exists;
				result.push_back(dep);
				if (!exists) {
					broken_count++;
				}
			}

			if (p_recursive && exists && !visited.has(resolved)) {
				visited.insert(resolved);
				queue.push_back(resolved);
			}
		}
	}

	if (r_broken_count) {
		*r_broken_count = broken_count;
	}
	return result;
}

Vector<AuthoringCommandSpec> AssetService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	// asset.scan
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.scan";
		s.summary = "Scan res:// headlessly, import new/changed assets, and persist .godot/uid_cache.bin.";
		Dictionary props;
		props["deterministic_uid"] = boolean_prop("Use deterministic SHA-256 63-bit UIDs derived from canonical res:// paths (default true).");
		props["full"] = boolean_prop("Force full filesystem scan (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// asset.import
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.import";
		s.summary = "Import (or copy external src_path into res:// and import) an asset through Godot's ResourceImporter pipeline.";
		Dictionary props;
		props["path"] = string_prop("Target res:// path of the asset.");
		props["src_path"] = string_prop("Optional external filesystem path to copy into 'path' before importing.");
		props["importer"] = string_prop("Optional explicit ResourceImporter name (e.g. 'texture', 'wav', 'scene', 'font_data_dynamic').");
		props["options"] = object();
		props["deterministic_uid"] = boolean_prop("Generate deterministic SHA-256 63-bit UID if none exists (default true).");
		props["regenerate_uid"] = boolean_prop("Force regenerating UID even if .import already has one (default false).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// asset.reimport
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.reimport";
		s.summary = "Reimport one or more res:// asset paths with optional option overrides (transactional rollback-safe).";
		Dictionary props;
		props["paths"] = array_prop(string_prop(), "Array of res:// paths to reimport.");
		props["path"] = string_prop("Single res:// path fallback if 'paths' is omitted.");
		props["importer"] = string_prop("Optional importer override.");
		props["options"] = object();
		props["deterministic_uid"] = boolean_prop("Use deterministic SHA-256 UIDs (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// asset.get_import_options (+ alias asset.import_options_get)
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.get_import_options";
		s.summary = "Inspect active importer, presets, defaults, and current .import options for an asset.";
		Dictionary props;
		props["path"] = string_prop("res:// path of the asset.");
		props["importer"] = string_prop("Optional importer name to inspect instead of the active one.");
		props["preset"] = integer_prop("Optional preset index (default 0).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);

		AuthoringCommandSpec alias = s;
		alias.cmd = "asset.import_options_get";
		specs.push_back(alias);
	}

	// asset.set_import_options (+ alias asset.import_options_set)
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.set_import_options";
		s.summary = "Update .import options (and optional importer) for an asset and optionally reimport immediately.";
		Dictionary props;
		props["path"] = string_prop("res:// path of the asset.");
		props["options"] = object();
		props["importer"] = string_prop("Optional importer name override.");
		props["reimport"] = boolean_prop("Reimport immediately after writing .import (default true).");
		props["deterministic_uid"] = boolean_prop("Use deterministic SHA-256 UIDs (default true).");
		s.args_schema = object(props, req("path", "options"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);

		AuthoringCommandSpec alias = s;
		alias.cmd = "asset.import_options_set";
		specs.push_back(alias);
	}

	// asset.list
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.list";
		s.summary = "List assets in the project filesystem with type, UID, and import status.";
		Dictionary props;
		props["dir"] = string_prop("Directory to list (default 'res://').");
		props["recursive"] = boolean_prop("Recurse into subdirectories (default true).");
		props["type"] = string_prop("Optional Godot resource type filter (e.g. 'CompressedTexture2D', 'PackedScene').");
		props["extension"] = string_prop("Optional file extension filter (e.g. 'png', 'glb').");
		props["include_unimported"] = boolean_prop("Include files without .import sidecars (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);
	}

	// asset.uid_resolve (+ alias asset.uid)
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.uid_resolve";
		s.summary = "Bidirectional uid:// <-> res:// resolution (optionally ensuring deterministic UID assignment).";
		Dictionary props;
		props["target"] = string_prop("Either a 'uid://...' or 'res://...' string.");
		props["uid"] = string_prop("Explicit 'uid://...' string to resolve to a res:// path.");
		props["path"] = string_prop("Explicit 'res://...' path to resolve to a uid:// string.");
		props["ensure_uid"] = boolean_prop("If resolving a path with no UID yet, assign and persist one (default false).");
		props["deterministic_uid"] = boolean_prop("Use deterministic SHA-256 UID when ensuring a UID (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);

		AuthoringCommandSpec alias = s;
		alias.cmd = "asset.uid";
		specs.push_back(alias);
	}

	// asset.deps
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.deps";
		s.summary = "List outgoing dependencies of a resource or scene.";
		Dictionary props;
		props["path"] = string_prop("res:// path of the resource.");
		props["recursive"] = boolean_prop("Collect transitive dependencies (default false).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);
	}

	// asset.slice_sprite_sheet
	{
		AuthoringCommandSpec s;
		s.cmd = "asset.slice_sprite_sheet";
		s.summary = "Slice a sprite sheet texture by uniform grid or alpha connected-region autoslice into SpriteFrames and/or AtlasTexture sub-regions.";
		Dictionary props;
		props["texture_path"] = string_prop("res:// path to the source sprite sheet image/texture.");
		Array modes;
		modes.push_back("grid");
		modes.push_back("alpha");
		modes.push_back("autoslice");
		props["mode"] = string_prop("Slicing mode: 'grid', 'alpha', or 'autoslice'.", modes);
		props["columns"] = integer_prop("Number of horizontal columns (grid mode).");
		props["rows"] = integer_prop("Number of vertical rows (grid mode).");
		props["frame_width"] = integer_prop("Explicit frame width in pixels (grid mode).");
		props["frame_height"] = integer_prop("Explicit frame height in pixels (grid mode).");
		props["offset_x"] = integer_prop("Grid X offset in pixels (default 0).");
		props["offset_y"] = integer_prop("Grid Y offset in pixels (default 0).");
		props["separation_x"] = integer_prop("Grid horizontal separation in pixels (default 0).");
		props["separation_y"] = integer_prop("Grid vertical separation in pixels (default 0).");
		props["skip_empty"] = boolean_prop("Skip fully transparent grid cells (default false).");
		props["frames"] = array_prop(integer_prop(), "Optional ordered subset of grid frame indices to keep.");
		props["alpha_threshold"] = number_prop("Alpha threshold for opaque pixels in alpha/autoslice mode (default 0.01).");
		props["min_size"] = integer_prop("Minimum width/height in pixels for alpha regions (default 1).");
		props["padding"] = integer_prop("Optional pixel padding around detected alpha regions (default 0).");
		props["output_path"] = string_prop("Optional res:// path (.tres/.res) to save a SpriteFrames resource.");
		props["animation_name"] = string_prop("Animation name inside SpriteFrames (default 'default').");
		props["fps"] = number_prop("Animation playback FPS (default 5.0).");
		props["loop"] = boolean_prop("Whether the animation loops (default true).");
		props["save_atlas_dir"] = string_prop("Optional res:// directory to save individual AtlasTexture .tres files.");
		props["prefix"] = string_prop("Filename prefix for saved AtlasTexture files.");
		s.args_schema = object(props, req("texture_path"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult AssetService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (p_cmd == "asset.scan") {
		return _cmd_scan(p_args, p_ctx);
	}
	if (p_cmd == "asset.import") {
		return _cmd_import(p_args, p_ctx);
	}
	if (p_cmd == "asset.reimport") {
		return _cmd_reimport(p_args, p_ctx);
	}
	if (p_cmd == "asset.get_import_options" || p_cmd == "asset.import_options_get") {
		return _cmd_get_import_options(p_args, p_ctx);
	}
	if (p_cmd == "asset.set_import_options" || p_cmd == "asset.import_options_set") {
		return _cmd_set_import_options(p_args, p_ctx);
	}
	if (p_cmd == "asset.list") {
		return _cmd_list(p_args, p_ctx);
	}
	if (p_cmd == "asset.uid_resolve" || p_cmd == "asset.uid") {
		return _cmd_uid_resolve(p_args, p_ctx);
	}
	if (p_cmd == "asset.deps") {
		return _cmd_deps(p_args, p_ctx);
	}
	if (p_cmd == "asset.slice_sprite_sheet") {
		return _cmd_slice_sprite_sheet(p_args, p_ctx);
	}
	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, "Unknown asset command: " + p_cmd);
}

AuthoringOpResult AssetService::_cmd_scan(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;
	const bool full = p_args.has("full") ? bool(p_args["full"]) : true;

	_ensure_ready_internal(p_ctx, deterministic_uid);

	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		p_ctx.session->transaction().snapshot_uid_cache();
	}

	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	if (!efs) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", "asset.scan", "EditorFileSystem singleton could not be initialized.");
	}

	efs->set_use_threads(false);
	if (full || efs->doing_first_scan()) {
		efs->scan();
	} else {
		efs->scan_changes();
	}

	if (ResourceUID::get_singleton()) {
		ResourceUID::get_singleton()->save_to_cache();
	}

	int imported_count = 0;
	int uid_count = 0;
	Array files;
	int total = count_efs_files(efs->get_filesystem(), imported_count, uid_count, &files);

	Dictionary res;
	res["scanned"] = true;
	res["deterministic_uid"] = deterministic_uid;
	res["file_count"] = total;
	res["imported_count"] = imported_count;
	res["uid_count"] = uid_count;
	res["uid_cache_file"] = ResourceUID::get_cache_file();
	res["files"] = files;
	return AuthoringOpResult::success(res);
}

Error AssetService::_import_single_file(const String &p_res_path, const String &p_custom_importer, const Dictionary &p_options, bool p_deterministic_uid, bool p_regenerate_uid, AuthoringContext &p_ctx, Dictionary &r_info, String &r_error_msg) {
	_ensure_ready_internal(p_ctx, p_deterministic_uid);

	if (!FileAccess::exists(p_res_path)) {
		r_error_msg = vformat("Source asset does not exist: '%s'.", p_res_path);
		return ERR_FILE_NOT_FOUND;
	}

	ResourceFormatImporter *rfi = ResourceFormatImporter::get_singleton();
	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	if (!rfi || !efs) {
		r_error_msg = "ResourceFormatImporter or EditorFileSystem is unavailable.";
		return ERR_UNCONFIGURED;
	}

	// Determine target importer.
	String importer_name = p_custom_importer;
	String existing_importer;
	Vector<String> existing_dest_files;

	if (FileAccess::exists(p_res_path + ".import")) {
		Ref<ConfigFile> cf;
		cf.instantiate();
		if (cf->load(p_res_path + ".import") == OK) {
			if (cf->has_section_key("remap", "importer")) {
				existing_importer = cf->get_value("remap", "importer");
			}
			if (importer_name.is_empty()) {
				importer_name = existing_importer;
			}
			if (cf->has_section_key("deps", "dest_files")) {
				Array df = cf->get_value("deps", "dest_files");
				for (int i = 0; i < df.size(); i++) {
					existing_dest_files.push_back(String(df[i]));
				}
			}
		}
	}

	Ref<ResourceImporter> importer;
	if (!importer_name.is_empty() && importer_name != "keep" && importer_name != "skip") {
		importer = rfi->get_importer_by_name(importer_name);
		if (importer.is_null()) {
			r_error_msg = vformat("Unknown importer '%s' for asset '%s'.", importer_name, p_res_path);
			return ERR_INVALID_PARAMETER;
		}
	} else if (importer_name.is_empty()) {
		importer = rfi->get_importer_by_file(p_res_path);
		if (importer.is_null()) {
			r_error_msg = vformat("No ResourceImporter recognizes file extension of '%s'.", p_res_path);
			return ERR_FILE_UNRECOGNIZED;
		}
		importer_name = importer->get_importer_name();
	}

	// Snapshot files in transaction BEFORE mutating anything on disk.
	const String base_path = rfi->get_import_base_path(p_res_path);
	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		AuthoringTransaction &txn = p_ctx.session->transaction();
		txn.snapshot_uid_cache();
		txn.record_file_mutation(p_res_path + ".import");
		txn.record_file_mutation(base_path + ".md5");
		txn.record_resource_cache_touch(p_res_path);
		for (const String &df : existing_dest_files) {
			txn.record_file_mutation(df);
		}
		if (importer.is_valid() && !importer->get_save_extension().is_empty()) {
			const String save_ext = importer->get_save_extension();
			txn.record_file_creation(base_path + "." + save_ext);
			if (save_ext == "ctex") {
				static const char *k_variants[] = { "s3tc", "bptc", "etc2", "astc", "rgtc" };
				for (const char *v : k_variants) {
					txn.record_file_creation(base_path + "." + String(v) + ".ctex");
				}
			}
		}
	}

	// Handle keep/skip special importers.
	if (importer_name == "keep" || importer_name == "skip") {
		Ref<ConfigFile> cf;
		cf.instantiate();
		cf->set_value("remap", "importer", importer_name);
		Error serr = cf->save(p_res_path + ".import");
		if (serr != OK) {
			r_error_msg = vformat("Failed to write '%s.import' (err=%d).", p_res_path, int(serr));
			return serr;
		}
		efs->update_file(p_res_path);
		r_info["path"] = p_res_path;
		r_info["uid"] = String();
		r_info["uid_int"] = int64_t(ResourceUID::INVALID_ID);
		r_info["importer"] = importer_name;
		r_info["resource_type"] = String();
		r_info["dest_files"] = Array();
		r_info["deps"] = Array();
		r_info["import_file"] = p_res_path + ".import";
		return OK;
	}

	// Convert caller option overrides to exact Godot Variant types expected by the importer.
	List<ResourceImporter::ImportOption> opts;
	importer->get_import_options(p_res_path, &opts);
	HashMap<StringName, ResourceImporter::ImportOption> opt_map;
	for (const ResourceImporter::ImportOption &opt : opts) {
		opt_map[opt.option.name] = opt;
	}

	HashMap<StringName, Variant> custom_params;
	if (!p_options.is_empty()) {
		Array keys = p_options.keys();
		for (int i = 0; i < keys.size(); i++) {
			String key = keys[i];
			Variant raw_val = p_options[keys[i]];
			if (opt_map.has(key)) {
				const PropertyInfo &pi = opt_map[key].option;
				Variant converted;
				String conv_err;
				if (ProtocolSchema::from_json_compatible(raw_val, pi.type, converted, pi.hint, pi.hint_string, &conv_err)) {
					custom_params[key] = converted;
				} else {
					r_error_msg = vformat("Invalid import option '%s': %s", key, conv_err);
					return ERR_INVALID_PARAMETER;
				}
			} else {
				custom_params[key] = raw_val;
			}
		}
	}

	// If switching importers or forcing UID regeneration, clear stale .import params/uid first.
	if (FileAccess::exists(p_res_path + ".import") && ((!existing_importer.is_empty() && existing_importer != importer_name) || p_regenerate_uid)) {
		Ref<ConfigFile> cf;
		cf.instantiate();
		if (cf->load(p_res_path + ".import") == OK) {
			if (!existing_importer.is_empty() && existing_importer != importer_name) {
				cf->set_value("remap", "importer", importer_name);
				if (cf->has_section("params")) {
					cf->erase_section("params");
				}
			}
			if (p_regenerate_uid && cf->has_section_key("remap", "uid")) {
				cf->erase_section_key("remap", "uid");
			}
			cf->save(p_res_path + ".import");
		}
	}

	// Ensure file is registered in EditorFileSystem before reimport_single_file.
	int existing_idx = -1;
	if (!efs->find_file(p_res_path, &existing_idx)) {
		efs->update_file(p_res_path);
	}
	bool in_efs = efs->find_file(p_res_path, &existing_idx) != nullptr;

	// Run exact Godot ResourceImporter pipeline via EditorFileSystem.
	EditorFileSystem::set_deterministic_uid_generator(p_deterministic_uid ? &AssetService::compute_deterministic_uid : nullptr);
	Error err = efs->reimport_single_file(p_res_path, custom_params, importer_name, in_efs);
	if (err != OK) {
		r_error_msg = vformat("ResourceImporter '%s' failed importing '%s' (err=%d).", importer_name, p_res_path, int(err));
		return err;
	}

	if (!in_efs) {
		efs->update_file(p_res_path);
	}

	// Read back authoritative .import metadata & persist uid_cache.bin.
	ResourceUID::ID final_uid = ResourceUID::INVALID_ID;
	String final_type = importer->get_resource_type();
	Array dest_files;

	Ref<ConfigFile> out_cf;
	out_cf.instantiate();
	if (out_cf->load(p_res_path + ".import") == OK) {
		if (out_cf->has_section_key("remap", "uid")) {
			final_uid = ResourceUID::get_singleton()->text_to_id(out_cf->get_value("remap", "uid"));
		}
		if (out_cf->has_section_key("remap", "type")) {
			final_type = out_cf->get_value("remap", "type");
		}
		if (out_cf->has_section_key("deps", "dest_files")) {
			Array df = out_cf->get_value("deps", "dest_files");
			for (int i = 0; i < df.size(); i++) {
				dest_files.push_back(String(df[i]));
			}
		} else if (out_cf->has_section_key("remap", "path")) {
			dest_files.push_back(String(out_cf->get_value("remap", "path")));
		}
	}

	if (final_uid != ResourceUID::INVALID_ID && ResourceUID::get_singleton()) {
		if (ResourceUID::get_singleton()->has_id(final_uid)) {
			ResourceUID::get_singleton()->set_id(final_uid, p_res_path);
		} else {
			ResourceUID::get_singleton()->add_id(final_uid, p_res_path);
		}
		ResourceUID::get_singleton()->save_to_cache();
	}

	Array deps = collect_dependencies_array(p_res_path, false);

	r_info["path"] = p_res_path;
	r_info["uid"] = final_uid != ResourceUID::INVALID_ID ? ResourceUID::get_singleton()->id_to_text(final_uid) : String();
	r_info["uid_int"] = int64_t(final_uid);
	r_info["importer"] = importer_name;
	r_info["resource_type"] = final_type;
	r_info["dest_files"] = dest_files;
	r_info["deps"] = deps;
	r_info["import_file"] = p_res_path + ".import";
	return OK;
}

AuthoringOpResult AssetService::_cmd_import(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String raw_path = p_args.get("path", "");
	const String res_path = canonicalize_res_path(raw_path, p_ctx);
	if (res_path.is_empty() || !res_path.begins_with("res://") || res_path == "res://") {
		return AuthoringOpResult::failure("INVALID_ARGS", raw_path, "Valid 'path' inside res:// is required.");
	}

	const String src_path = p_args.get("src_path", "");
	const String importer = p_args.get("importer", "");
	const Dictionary options = p_args.get("options", Dictionary());
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;
	const bool regenerate_uid = p_args.has("regenerate_uid") ? bool(p_args["regenerate_uid"]) : false;

	// If external src_path is given, copy it into res_path first (with full transaction tracking).
	if (!src_path.is_empty()) {
		String src_abs = src_path;
		if (src_abs.begins_with("res://")) {
			src_abs = ProjectSettings::get_singleton()->globalize_path(src_abs);
		}
		if (!FileAccess::exists(src_abs)) {
			return AuthoringOpResult::failure("FILE_NOT_FOUND", src_path, vformat("External source file does not exist: '%s'.", src_path));
		}

		String dst_abs = ProjectSettings::get_singleton()->globalize_path(res_path);
		String dst_dir = dst_abs.get_base_dir();

		if (p_ctx.session && p_ctx.session->transaction().is_active()) {
			record_dir_chain_creation(p_ctx.session->transaction(), dst_dir);
			p_ctx.session->transaction().record_file_creation(res_path);
		}

		if (!DirAccess::dir_exists_absolute(dst_dir)) {
			Error derr = DirAccess::make_dir_recursive_absolute(dst_dir);
			if (derr != OK) {
				return AuthoringOpResult::failure("IO_ERROR", res_path, vformat("Failed to create directory '%s' (err=%d).", dst_dir, int(derr)));
			}
		}

		String copy_err;
		if (!copy_binary_file(src_abs, dst_abs, copy_err)) {
			return AuthoringOpResult::failure("IO_ERROR", res_path, copy_err);
		}
	}

	Dictionary info;
	String err_msg;
	Error err = _import_single_file(res_path, importer, options, deterministic_uid, regenerate_uid, p_ctx, info, err_msg);
	if (err != OK) {
		String code = (err == ERR_FILE_NOT_FOUND) ? "FILE_NOT_FOUND" : (err == ERR_INVALID_PARAMETER ? "INVALID_ARGS" : "IMPORT_FAILED");
		return AuthoringOpResult::failure(code, res_path, err_msg);
	}
	return AuthoringOpResult::success(info);
}

AuthoringOpResult AssetService::_cmd_reimport(const Dictionary &p_args, AuthoringContext &p_ctx) {
	Vector<String> paths;
	if (p_args.has("paths") && p_args["paths"].get_type() == Variant::ARRAY) {
		Array arr = p_args["paths"];
		for (int i = 0; i < arr.size(); i++) {
			String p = canonicalize_res_path(String(arr[i]), p_ctx);
			if (!p.is_empty()) {
				paths.push_back(p);
			}
		}
	} else if (p_args.has("path")) {
		String p = canonicalize_res_path(String(p_args["path"]), p_ctx);
		if (!p.is_empty()) {
			paths.push_back(p);
		}
	}

	if (paths.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "asset.reimport", "Provide a non-empty 'paths' array (or 'path' string).");
	}

	const String importer = p_args.get("importer", "");
	const Dictionary options = p_args.get("options", Dictionary());
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;

	Array reimported;
	for (const String &path : paths) {
		Dictionary info;
		String err_msg;
		Error err = _import_single_file(path, importer, options, deterministic_uid, false, p_ctx, info, err_msg);
		if (err != OK) {
			String code = (err == ERR_FILE_NOT_FOUND) ? "FILE_NOT_FOUND" : (err == ERR_INVALID_PARAMETER ? "INVALID_ARGS" : "IMPORT_FAILED");
			return AuthoringOpResult::failure(code, path, err_msg);
		}
		reimported.push_back(info);
	}

	Dictionary res;
	res["reimported"] = reimported;
	res["count"] = reimported.size();
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_get_import_options(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String res_path = canonicalize_res_path(p_args.get("path", ""), p_ctx);
	if (res_path.is_empty() || !FileAccess::exists(res_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Asset not found: '%s'.", res_path));
	}

	_ensure_ready_internal(p_ctx, true);
	ResourceFormatImporter *rfi = ResourceFormatImporter::get_singleton();

	String requested_importer = p_args.get("importer", "");
	int preset = p_args.has("preset") ? int(p_args["preset"]) : 0;

	Ref<ConfigFile> cf;
	cf.instantiate();
	bool has_import_file = FileAccess::exists(res_path + ".import") && cf->load(res_path + ".import") == OK;

	String active_importer = requested_importer;
	if (active_importer.is_empty() && has_import_file && cf->has_section_key("remap", "importer")) {
		active_importer = cf->get_value("remap", "importer");
	}

	Ref<ResourceImporter> importer;
	if (!active_importer.is_empty() && active_importer != "keep" && active_importer != "skip") {
		importer = rfi->get_importer_by_name(active_importer);
	}
	if (importer.is_null() && active_importer != "keep" && active_importer != "skip") {
		importer = rfi->get_importer_by_file(res_path);
		if (importer.is_valid()) {
			active_importer = importer->get_importer_name();
		}
	}

	// List all available importers for this file.
	List<Ref<ResourceImporter>> avail_list;
	rfi->get_importers_for_file(res_path, &avail_list);
	Array available_importers;
	for (const Ref<ResourceImporter> &imp : avail_list) {
		Dictionary d;
		d["name"] = imp->get_importer_name();
		d["visible_name"] = imp->get_visible_name();
		d["resource_type"] = imp->get_resource_type();
		d["save_extension"] = imp->get_save_extension();
		available_importers.push_back(d);
	}

	Dictionary res;
	res["path"] = res_path;
	res["has_import_file"] = has_import_file;
	res["importer"] = active_importer;
	res["available_importers"] = available_importers;

	if (importer.is_null()) {
		res["options"] = Dictionary();
		res["option_specs"] = Array();
		res["presets"] = Array();
		return AuthoringOpResult::success(res);
	}

	List<ResourceImporter::ImportOption> opts;
	importer->get_import_options(res_path, &opts, preset);

	HashMap<StringName, Variant> current_values;
	for (const ResourceImporter::ImportOption &opt : opts) {
		current_values[opt.option.name] = opt.default_value;
	}
	if (has_import_file && cf->has_section("params") && (!cf->has_section_key("remap", "importer") || String(cf->get_value("remap", "importer")) == active_importer)) {
		Vector<String> keys = cf->get_section_keys("params");
		for (const String &k : keys) {
			current_values[k] = cf->get_value("params", k);
		}
	}

	Dictionary options_dict;
	Array option_specs;
	for (const ResourceImporter::ImportOption &opt : opts) {
		Variant cur_val = current_values.has(opt.option.name) ? current_values[opt.option.name] : opt.default_value;
		options_dict[opt.option.name] = ProtocolSchema::to_json_compatible(cur_val);

		Dictionary spec;
		spec["name"] = opt.option.name;
		spec["type"] = Variant::get_type_name(opt.option.type);
		spec["hint"] = int(opt.option.hint);
		spec["hint_string"] = opt.option.hint_string;
		spec["default"] = ProtocolSchema::to_json_compatible(opt.default_value);
		spec["value"] = ProtocolSchema::to_json_compatible(cur_val);
		spec["visible"] = importer->get_option_visibility(res_path, opt.option.name, current_values);
		option_specs.push_back(spec);
	}

	Array presets;
	for (int i = 0; i < importer->get_preset_count(); i++) {
		Dictionary p;
		p["index"] = i;
		p["name"] = importer->get_preset_name(i);
		presets.push_back(p);
	}

	res["resource_type"] = importer->get_resource_type();
	res["save_extension"] = importer->get_save_extension();
	res["options"] = options_dict;
	res["option_specs"] = option_specs;
	res["presets"] = presets;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_set_import_options(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String res_path = canonicalize_res_path(p_args.get("path", ""), p_ctx);
	if (res_path.is_empty() || !FileAccess::exists(res_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Asset not found: '%s'.", res_path));
	}

	const Dictionary options = p_args.get("options", Dictionary());
	const String importer_name = p_args.get("importer", "");
	const bool do_reimport = p_args.has("reimport") ? bool(p_args["reimport"]) : true;
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;

	if (do_reimport) {
		Dictionary info;
		String err_msg;
		Error err = _import_single_file(res_path, importer_name, options, deterministic_uid, false, p_ctx, info, err_msg);
		if (err != OK) {
			String code = (err == ERR_INVALID_PARAMETER) ? "INVALID_ARGS" : "IMPORT_FAILED";
			return AuthoringOpResult::failure(code, res_path, err_msg);
		}
		info["reimported"] = true;
		return AuthoringOpResult::success(info);
	}

	// Write options directly to .import without reimporting yet.
	_ensure_ready_internal(p_ctx, deterministic_uid);
	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		p_ctx.session->transaction().record_file_mutation(res_path + ".import");
	}

	Ref<ConfigFile> cf;
	cf.instantiate();
	if (FileAccess::exists(res_path + ".import")) {
		cf->load(res_path + ".import");
	}

	String target_importer = importer_name;
	if (target_importer.is_empty() && cf->has_section_key("remap", "importer")) {
		target_importer = cf->get_value("remap", "importer");
	}
	if (target_importer.is_empty()) {
		Ref<ResourceImporter> imp = ResourceFormatImporter::get_singleton()->get_importer_by_file(res_path);
		if (imp.is_valid()) {
			target_importer = imp->get_importer_name();
		}
	}
	if (!target_importer.is_empty()) {
		cf->set_value("remap", "importer", target_importer);
	}

	Ref<ResourceImporter> imp = ResourceFormatImporter::get_singleton()->get_importer_by_name(target_importer);
	HashMap<StringName, ResourceImporter::ImportOption> opt_map;
	if (imp.is_valid()) {
		List<ResourceImporter::ImportOption> opts;
		imp->get_import_options(res_path, &opts);
		for (const ResourceImporter::ImportOption &o : opts) {
			opt_map[o.option.name] = o;
		}
	}

	Array keys = options.keys();
	for (int i = 0; i < keys.size(); i++) {
		String key = keys[i];
		Variant val = options[keys[i]];
		if (opt_map.has(key)) {
			Variant converted;
			String conv_err;
			if (!ProtocolSchema::from_json_compatible(val, opt_map[key].option.type, converted, opt_map[key].option.hint, opt_map[key].option.hint_string, &conv_err)) {
				return AuthoringOpResult::failure("INVALID_ARGS", key, vformat("Invalid option '%s': %s", key, conv_err));
			}
			val = converted;
		}
		cf->set_value("params", key, val);
	}

	Error serr = cf->save(res_path + ".import");
	if (serr != OK) {
		return AuthoringOpResult::failure("IO_ERROR", res_path + ".import", vformat("Failed to save '%s.import' (err=%d).", res_path, int(serr)));
	}

	Dictionary res;
	res["path"] = res_path;
	res["importer"] = target_importer;
	res["import_file"] = res_path + ".import";
	res["reimported"] = false;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_list(const Dictionary &p_args, AuthoringContext &p_ctx) {
	_ensure_ready_internal(p_ctx, true);

	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	if (efs->doing_first_scan()) {
		efs->scan();
	}

	const String raw_dir = p_args.get("dir", "res://");
	const String dir = canonicalize_res_path(raw_dir.is_empty() ? String("res://") : raw_dir, p_ctx);
	const bool recursive = p_args.has("recursive") ? bool(p_args["recursive"]) : true;
	const String type_filter = p_args.get("type", "");
	const String ext_filter = p_args.get("extension", "");
	const bool include_unimported = p_args.has("include_unimported") ? bool(p_args["include_unimported"]) : true;

	EditorFileSystemDirectory *root = efs->get_filesystem_path(dir);
	if (!root) {
		// Rescan once in case directory was created externally.
		efs->scan();
		root = efs->get_filesystem_path(dir);
	}
	if (!root) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", dir, vformat("Directory not found in project filesystem: '%s'.", dir));
	}

	Array assets;
	collect_efs_entries(root, dir, recursive, type_filter, ext_filter, include_unimported, assets);

	Dictionary res;
	res["dir"] = dir;
	res["count"] = assets.size();
	res["assets"] = assets;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_uid_resolve(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const bool ensure_uid = p_args.has("ensure_uid") ? bool(p_args["ensure_uid"]) : false;
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;
	_ensure_ready_internal(p_ctx, deterministic_uid);

	String input = p_args.get("target", "");
	if (input.is_empty() && p_args.has("uid")) {
		input = String(p_args["uid"]);
	}
	if (input.is_empty() && p_args.has("path")) {
		input = String(p_args["path"]);
	}
	if (input.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "asset.uid_resolve", "Provide 'target', 'uid', or 'path'.");
	}

	ResourceUID *ruid = ResourceUID::get_singleton();
	EditorFileSystem *efs = EditorFileSystem::get_singleton();

	Dictionary res;
	if (input.begins_with("uid://")) {
		ResourceUID::ID id = ruid->text_to_id(input);
		if (id == ResourceUID::INVALID_ID) {
			return AuthoringOpResult::failure("INVALID_UID", input, vformat("Malformed UID string: '%s'.", input));
		}

		String resolved_path;
		if (ruid->has_id(id)) {
			resolved_path = ruid->get_id_path(id);
		} else {
			// Try scanning filesystem once to populate UIDs from .import / .uid / .tscn / .tres files.
			if (efs && efs->doing_first_scan()) {
				efs->scan();
			} else {
				EditorFileSystem::scan_for_uid();
			}
			if (ruid->has_id(id)) {
				resolved_path = ruid->get_id_path(id);
			}
		}

		res["direction"] = "uid_to_path";
		res["uid"] = input;
		res["uid_int"] = int64_t(id);
		res["path"] = resolved_path;
		res["valid"] = !resolved_path.is_empty();
		res["exists"] = !resolved_path.is_empty() && FileAccess::exists(resolved_path);
		return AuthoringOpResult::success(res);
	}

	// path -> uid
	String res_path = canonicalize_res_path(input, p_ctx);
	ResourceUID::ID id = ResourceUID::INVALID_ID;

	if (FileAccess::exists(res_path + ".import")) {
		id = ResourceFormatImporter::get_singleton()->get_resource_uid(res_path);
	}
	if (id == ResourceUID::INVALID_ID && FileAccess::exists(res_path)) {
		id = ResourceLoader::get_resource_uid(res_path);
	}
	if (id == ResourceUID::INVALID_ID && efs) {
		id = efs->get_file_uid(res_path);
	}
	if (id == ResourceUID::INVALID_ID && FileAccess::exists(res_path + ".uid")) {
		Ref<FileAccess> uf = FileAccess::open(res_path + ".uid", FileAccess::READ);
		if (uf.is_valid()) {
			id = ruid->text_to_id(uf->get_line().strip_edges());
		}
	}

	if (id == ResourceUID::INVALID_ID && ensure_uid) {
		if (!FileAccess::exists(res_path)) {
			return AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Cannot ensure UID for non-existent path: '%s'.", res_path));
		}
		if (p_ctx.session && p_ctx.session->transaction().is_active()) {
			p_ctx.session->transaction().snapshot_uid_cache();
			p_ctx.session->transaction().record_file_mutation(res_path + ".uid");
			p_ctx.session->transaction().record_file_mutation(res_path + ".import");
		}
		id = deterministic_uid ? compute_deterministic_uid(res_path) : ruid->create_id_for_path(res_path);
		if (ruid->has_id(id)) {
			ruid->set_id(id, res_path);
		} else {
			ruid->add_id(id, res_path);
		}
		if (FileAccess::exists(res_path + ".import")) {
			ResourceSaver::set_uid(res_path, id);
		} else if (ResourceLoader::should_create_uid_file(res_path)) {
			Ref<FileAccess> uf = FileAccess::open(res_path + ".uid", FileAccess::WRITE);
			if (uf.is_valid()) {
				uf->store_line(ruid->id_to_text(id));
			}
		} else {
			ResourceSaver::set_uid(res_path, id);
		}
		ruid->save_to_cache();
		if (efs) {
			efs->update_file(res_path);
		}
	}

	res["direction"] = "path_to_uid";
	res["path"] = res_path;
	res["uid"] = id != ResourceUID::INVALID_ID ? ruid->id_to_text(id) : String();
	res["uid_int"] = int64_t(id);
	res["valid"] = (id != ResourceUID::INVALID_ID);
	res["exists"] = FileAccess::exists(res_path);
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_deps(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String res_path = canonicalize_res_path(p_args.get("path", ""), p_ctx);
	if (res_path.is_empty() || !FileAccess::exists(res_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Asset not found: '%s'.", res_path));
	}
	_ensure_ready_internal(p_ctx, true);

	const bool recursive = p_args.has("recursive") ? bool(p_args["recursive"]) : false;
	int broken_count = 0;
	Array deps = collect_dependencies_array(res_path, recursive, &broken_count);

	Dictionary res;
	res["path"] = res_path;
	res["count"] = deps.size();
	res["broken_count"] = broken_count;
	res["dependencies"] = deps;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult AssetService::_cmd_slice_sprite_sheet(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String texture_path = canonicalize_res_path(p_args.get("texture_path", ""), p_ctx);
	if (texture_path.is_empty() || !FileAccess::exists(texture_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", texture_path, vformat("Sprite sheet texture not found: '%s'.", texture_path));
	}

	_ensure_ready_internal(p_ctx, true);

	// Load Texture2D (preferring imported ResourceLoader::load so AtlasTexture references external res:// path).
	Ref<Texture2D> texture;
	Ref<Image> image;

	if (FileAccess::exists(texture_path + ".import") || texture_path.ends_with(".tres") || texture_path.ends_with(".res")) {
		Ref<Resource> loaded = ResourceLoader::load(texture_path);
		texture = loaded;
		if (texture.is_valid()) {
			image = texture->get_image();
		}
	}

	if (image.is_null()) {
		String abs_tex = ProjectSettings::get_singleton()->globalize_path(texture_path);
		image = Image::load_from_file(abs_tex);
		if (image.is_null() || image->is_empty()) {
			return AuthoringOpResult::failure("IMPORT_FAILED", texture_path, vformat("Failed to load image data from '%s'.", texture_path));
		}
		if (texture.is_null()) {
			texture = ImageTexture::create_from_image(image);
		}
	}

	if (image->is_compressed()) {
		image = image->duplicate();
		image->decompress();
	}

	const int tex_w = image->get_width();
	const int tex_h = image->get_height();

	String mode = p_args.get("mode", "");
	if (mode.is_empty()) {
		if (p_args.has("columns") || p_args.has("rows") || p_args.has("frame_width") || p_args.has("frame_height")) {
			mode = "grid";
		} else {
			mode = "alpha";
		}
	}

	const float alpha_threshold = p_args.has("alpha_threshold") ? float(p_args["alpha_threshold"]) : 0.01f;
	Vector<Rect2i> regions;

	if (mode == "grid") {
		const int offset_x = p_args.has("offset_x") ? int(p_args["offset_x"]) : 0;
		const int offset_y = p_args.has("offset_y") ? int(p_args["offset_y"]) : 0;
		const int sep_x = p_args.has("separation_x") ? int(p_args["separation_x"]) : 0;
		const int sep_y = p_args.has("separation_y") ? int(p_args["separation_y"]) : 0;
		const bool skip_empty = p_args.has("skip_empty") ? bool(p_args["skip_empty"]) : false;

		int cols = p_args.has("columns") ? int(p_args["columns"]) : 0;
		int rows = p_args.has("rows") ? int(p_args["rows"]) : 0;
		int fw = p_args.has("frame_width") ? int(p_args["frame_width"]) : 0;
		int fh = p_args.has("frame_height") ? int(p_args["frame_height"]) : 0;

		const int usable_w = MAX(0, tex_w - offset_x);
		const int usable_h = MAX(0, tex_h - offset_y);

		if (cols > 0 && fw <= 0) {
			fw = (usable_w - sep_x * (cols - 1)) / cols;
		} else if (fw > 0 && cols <= 0) {
			cols = (usable_w + sep_x) / (fw + sep_x);
		}
		if (rows > 0 && fh <= 0) {
			fh = (usable_h - sep_y * (rows - 1)) / rows;
		} else if (fh > 0 && rows <= 0) {
			rows = (usable_h + sep_y) / (fh + sep_y);
		}

		if (cols <= 0) {
			cols = 1;
			fw = usable_w;
		}
		if (rows <= 0) {
			rows = 1;
			fh = usable_h;
		}
		if (fw <= 0 || fh <= 0) {
			return AuthoringOpResult::failure("INVALID_ARGS", texture_path, "Grid slicing produced non-positive frame dimensions.");
		}

		Vector<Rect2i> grid_all;
		for (int r = 0; r < rows; r++) {
			for (int c = 0; c < cols; c++) {
				int rx = offset_x + c * (fw + sep_x);
				int ry = offset_y + r * (fh + sep_y);
				if (rx >= tex_w || ry >= tex_h) {
					continue;
				}
				Rect2i rect(rx, ry, MIN(fw, tex_w - rx), MIN(fh, tex_h - ry));
				grid_all.push_back(rect);
			}
		}

		if (p_args.has("frames") && p_args["frames"].get_type() == Variant::ARRAY) {
			Array frame_indices = p_args["frames"];
			for (int i = 0; i < frame_indices.size(); i++) {
				int idx = int(frame_indices[i]);
				if (idx >= 0 && idx < grid_all.size()) {
					if (!skip_empty || image_rect_has_opaque_pixel(image, grid_all[idx], alpha_threshold)) {
						regions.push_back(grid_all[idx]);
					}
				}
			}
		} else {
			for (const Rect2i &rect : grid_all) {
				if (!skip_empty || image_rect_has_opaque_pixel(image, rect, alpha_threshold)) {
					regions.push_back(rect);
				}
			}
		}
	} else if (mode == "alpha" || mode == "autoslice") {
		const int min_size = p_args.has("min_size") ? MAX(1, int(p_args["min_size"])) : 1;
		const int padding = p_args.has("padding") ? MAX(0, int(p_args["padding"])) : 0;
		regions = autoslice_image_alpha(image, alpha_threshold, min_size, padding);

		// Deterministic row-major sort (group by vertical overlap, then left-to-right).
		if (regions.size() > 1) {
			std::sort(regions.ptrw(), regions.ptrw() + regions.size(), [](const Rect2i &a, const Rect2i &b) {
				int a_cy = a.position.y + a.size.y / 2;
				int b_cy = b.position.y + b.size.y / 2;
				bool same_row = (a_cy >= b.position.y && a_cy <= b.position.y + b.size.y) ||
						(b_cy >= a.position.y && b_cy <= a.position.y + a.size.y);
				if (same_row) {
					if (a.position.x != b.position.x) {
						return a.position.x < b.position.x;
					}
					return a.position.y < b.position.y;
				}
				return a.position.y < b.position.y;
			});
		}
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "mode", "Invalid slice mode; expected 'grid', 'alpha', or 'autoslice'.");
	}

	Array regions_json;
	for (int i = 0; i < regions.size(); i++) {
		Dictionary rd;
		rd["index"] = i;
		rd["x"] = regions[i].position.x;
		rd["y"] = regions[i].position.y;
		rd["w"] = regions[i].size.x;
		rd["h"] = regions[i].size.y;
		regions_json.push_back(rd);
	}

	Dictionary res;
	res["texture_path"] = texture_path;
	res["mode"] = mode;
	res["texture_width"] = tex_w;
	res["texture_height"] = tex_h;
	res["frame_count"] = regions.size();
	res["regions"] = regions_json;

	// Optionally save SpriteFrames resource.
	const String output_path_raw = p_args.get("output_path", "");
	if (!output_path_raw.is_empty()) {
		const String output_path = canonicalize_res_path(output_path_raw, p_ctx);
		const String anim_name = p_args.get("animation_name", "default");
		const double fps = p_args.has("fps") ? double(p_args["fps"]) : 5.0;
		const bool loop = p_args.has("loop") ? bool(p_args["loop"]) : true;

		String out_dir = ProjectSettings::get_singleton()->globalize_path(output_path).get_base_dir();
		if (p_ctx.session && p_ctx.session->transaction().is_active()) {
			record_dir_chain_creation(p_ctx.session->transaction(), out_dir);
			p_ctx.session->transaction().record_file_mutation(output_path);
			p_ctx.session->transaction().record_resource_cache_touch(output_path);
			p_ctx.session->transaction().snapshot_uid_cache();
		}
		if (!DirAccess::dir_exists_absolute(out_dir)) {
			DirAccess::make_dir_recursive_absolute(out_dir);
		}

		Ref<SpriteFrames> sf;
		if (FileAccess::exists(output_path)) {
			sf = ResourceLoader::load(output_path, "SpriteFrames", ResourceFormatLoader::CACHE_MODE_IGNORE);
		}
		if (sf.is_null()) {
			sf.instantiate();
		}
		if (!sf->has_animation(anim_name)) {
			sf->add_animation(anim_name);
		} else {
			sf->clear(anim_name);
		}
		sf->set_animation_speed(anim_name, fps);
		sf->set_animation_loop_mode(anim_name, loop ? SpriteFrames::LOOP_LINEAR : SpriteFrames::LOOP_NONE);

		for (int i = 0; i < regions.size(); i++) {
			Ref<AtlasTexture> at;
			at.instantiate();
			at->set_atlas(texture);
			at->set_region(Rect2(regions[i]));
			sf->add_frame(anim_name, at, 1.0f, -1);
		}

		Error serr = ResourceSaver::save(sf, output_path);
		if (serr != OK) {
			return AuthoringOpResult::failure("IO_ERROR", output_path, vformat("Failed to save SpriteFrames '%s' (err=%d).", output_path, int(serr)));
		}
		if (EditorFileSystem::get_singleton()) {
			EditorFileSystem::get_singleton()->update_file(output_path);
		}
		if (ResourceUID::get_singleton()) {
			ResourceUID::get_singleton()->save_to_cache();
		}
		res["output_path"] = output_path;
		res["animation_name"] = anim_name;
	}

	// Optionally save individual AtlasTexture sub-resources.
	const String save_atlas_dir_raw = p_args.get("save_atlas_dir", "");
	if (!save_atlas_dir_raw.is_empty()) {
		const String save_atlas_dir = canonicalize_res_path(save_atlas_dir_raw, p_ctx);
		const String prefix = p_args.has("prefix") && !String(p_args["prefix"]).is_empty() ? String(p_args["prefix"]) : texture_path.get_file().get_basename();
		String abs_atlas_dir = ProjectSettings::get_singleton()->globalize_path(save_atlas_dir);
		if (p_ctx.session && p_ctx.session->transaction().is_active()) {
			record_dir_chain_creation(p_ctx.session->transaction(), abs_atlas_dir);
			p_ctx.session->transaction().snapshot_uid_cache();
		}
		if (!DirAccess::dir_exists_absolute(abs_atlas_dir)) {
			DirAccess::make_dir_recursive_absolute(abs_atlas_dir);
		}

		Array atlas_paths;
		for (int i = 0; i < regions.size(); i++) {
			String ap = save_atlas_dir.path_join(vformat("%s_%03d.tres", prefix, i));
			if (p_ctx.session && p_ctx.session->transaction().is_active()) {
				p_ctx.session->transaction().record_file_creation(ap);
				p_ctx.session->transaction().record_resource_cache_touch(ap);
			}
			Ref<AtlasTexture> at;
			at.instantiate();
			at->set_atlas(texture);
			at->set_region(Rect2(regions[i]));
			Error serr = ResourceSaver::save(at, ap);
			if (serr != OK) {
				return AuthoringOpResult::failure("IO_ERROR", ap, vformat("Failed to save AtlasTexture '%s' (err=%d).", ap, int(serr)));
			}
			if (EditorFileSystem::get_singleton()) {
				EditorFileSystem::get_singleton()->update_file(ap);
			}
			atlas_paths.push_back(ap);
		}
		if (ResourceUID::get_singleton()) {
			ResourceUID::get_singleton()->save_to_cache();
		}
		res["atlas_paths"] = atlas_paths;
	}

	return AuthoringOpResult::success(res);
}

void register_asset_service() {
	AuthoringServiceRegistry::register_service(memnew(AssetService));
}
