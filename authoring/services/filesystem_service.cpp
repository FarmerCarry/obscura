/**************************************************************************/
/*  filesystem_service.cpp                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "filesystem_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/services/asset_service.h"

#include "core/config/project_settings.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource.h"
#include "core/io/resource_importer.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/io/resource_uid.h"
#include "core/os/memory.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/list.h"

#include "editor/file_system/editor_file_system.h"

namespace {

static bool is_protected_res_path(const String &p_res_path) {
	if (p_res_path.is_empty() || p_res_path == "res://" || p_res_path == "res://project.godot") {
		return true;
	}
	String data_dir = ProjectSettings::get_singleton()->get_project_data_path();
	if (p_res_path == data_dir || p_res_path.begins_with(data_dir + "/")) {
		return true;
	}
	return false;
}

static bool copy_file_bytes(const String &p_src_res_or_abs, const String &p_dst_res_or_abs, String &r_err) {
	Error err = OK;
	Ref<FileAccess> fr = FileAccess::open(p_src_res_or_abs, FileAccess::READ, &err);
	if (err != OK || fr.is_null()) {
		r_err = vformat("Cannot read '%s' (err=%d).", p_src_res_or_abs, int(err));
		return false;
	}

	Ref<FileAccess> fw = FileAccess::open(p_dst_res_or_abs, FileAccess::WRITE, &err);
	if (err != OK || fw.is_null()) {
		r_err = vformat("Cannot write '%s' (err=%d).", p_dst_res_or_abs, int(err));
		return false;
	}

	uint8_t buf[65536];
	while (true) {
		uint64_t got = fr->get_buffer(buf, sizeof(buf));
		if (got == 0) {
			break;
		}
		if (!fw->store_buffer(buf, got)) {
			fw->close();
			fr->close();
			r_err = vformat("Failed writing '%s'.", p_dst_res_or_abs);
			return false;
		}
		if (got < sizeof(buf)) {
			break;
		}
	}
	fw->close();
	fr->close();
	return true;
}

static bool should_track_res_file(const String &p_res_path) {
	if (!p_res_path.begins_with("res://") || p_res_path == "res://") {
		return false;
	}
	String rel = p_res_path.trim_prefix("res://");
	if (rel.is_empty()) {
		return false;
	}
	String ext = p_res_path.get_extension().to_lower();
	if (ext == "import" || ext == "uid") {
		return false;
	}
	Vector<String> parts = rel.split("/");
	String cur_dir = "res://";
	for (int i = 0; i < parts.size(); i++) {
		if (parts[i].is_empty() || parts[i].begins_with(".")) {
			return false;
		}
		if (i < parts.size() - 1) {
			cur_dir = (cur_dir == "res://") ? ("res://" + parts[i]) : cur_dir.path_join(parts[i]);
			if (EditorFileSystem::_should_skip_directory(cur_dir)) {
				return false;
			}
		}
	}
	return true;
}

static void collect_project_files_recursive(const String &p_dir_res, Vector<String> &r_files, Vector<String> *r_dirs = nullptr, bool p_include_sidecars = false) {
	Ref<DirAccess> da = DirAccess::open(p_dir_res);
	if (da.is_null()) {
		return;
	}
	da->set_include_navigational(false);
	da->set_include_hidden(false);
	da->list_dir_begin();

	Vector<String> subdirs;
	Vector<String> files;
	while (true) {
		String item = da->get_next();
		if (item.is_empty()) {
			break;
		}
		if (item.begins_with(".")) {
			continue;
		}
		String full = p_dir_res == "res://" ? ("res://" + item) : p_dir_res.path_join(item);
		if (da->current_is_dir()) {
			if (EditorFileSystem::_should_skip_directory(full)) {
				continue;
			}
			subdirs.push_back(full);
		} else {
			if (!p_include_sidecars) {
				String ext = item.get_extension().to_lower();
				if (ext == "import" || ext == "uid") {
					continue;
				}
			}
			files.push_back(full);
		}
	}
	da->list_dir_end();

	files.sort();
	subdirs.sort();

	for (const String &f : files) {
		r_files.push_back(f);
	}
	for (const String &d : subdirs) {
		if (r_dirs) {
			r_dirs->push_back(d);
		}
		collect_project_files_recursive(d, r_files, r_dirs, p_include_sidecars);
	}
}

static ResourceUID::ID resolve_existing_uid(const String &p_res_path) {
	ResourceUID *ruid = ResourceUID::get_singleton();
	ResourceUID::ID uid = ResourceUID::INVALID_ID;
	if (FileAccess::exists(p_res_path + ".import")) {
		uid = ResourceFormatImporter::get_singleton()->get_resource_uid(p_res_path);
	}
	if (uid == ResourceUID::INVALID_ID && FileAccess::exists(p_res_path)) {
		uid = ResourceLoader::get_resource_uid(p_res_path);
	}
	if (uid == ResourceUID::INVALID_ID && EditorFileSystem::get_singleton()) {
		uid = EditorFileSystem::get_singleton()->get_file_uid(p_res_path);
	}
	if (uid == ResourceUID::INVALID_ID && FileAccess::exists(p_res_path + ".uid")) {
		Ref<FileAccess> uf = FileAccess::open(p_res_path + ".uid", FileAccess::READ);
		if (uf.is_valid() && ruid) {
			uid = ruid->text_to_id(uf->get_line().strip_edges());
		}
	}
	return uid;
}

static Vector<String> get_file_dep_paths(const String &p_file_res) {
	Vector<String> out;
	List<String> raw_deps;
	ResourceLoader::get_dependencies(p_file_res, &raw_deps, true);
	ResourceUID *ruid = ResourceUID::get_singleton();

	for (const String &raw : raw_deps) {
		Vector<String> parts = raw.split("::");
		String primary = parts.size() >= 1 ? parts[0] : raw;
		String fallback = parts.size() >= 3 ? parts[2] : String();

		String resolved = primary;
		if (primary.begins_with("uid://") && ruid) {
			ResourceUID::ID id = ruid->text_to_id(primary);
			if (id != ResourceUID::INVALID_ID && ruid->has_id(id)) {
				resolved = ruid->get_id_path(id);
			} else if (!fallback.is_empty()) {
				resolved = fallback;
			}
		}
		if (!resolved.is_empty() && !out.has(resolved)) {
			out.push_back(resolved);
		}
		if (!fallback.is_empty() && fallback != resolved && !out.has(fallback)) {
			out.push_back(fallback);
		}
	}
	return out;
}

static void find_project_setting_owners(const HashSet<String> &p_target_paths, Vector<String> &r_settings) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return;
	}
	HashSet<String> seen;

	auto check_path_setting = [&](const String &p_key, const String &p_raw_val) {
		if (p_raw_val.is_empty()) {
			return;
		}
		String stripped = p_raw_val.begins_with("*") ? p_raw_val.substr(1) : p_raw_val;
		String resolved = ResourceUID::ensure_path(stripped);
		if (p_target_paths.has(stripped) || p_target_paths.has(resolved)) {
			if (!seen.has(p_key)) {
				seen.insert(p_key);
				r_settings.push_back(p_key);
			}
		}
	};

	// Explicit core project.godot file settings.
	static const char *k_known_file_settings[] = {
		"application/run/main_scene",
		"application/config/icon",
		"application/boot_splash/image",
		"display/mouse_cursor/custom_image",
		"gui/theme/custom",
		"gui/theme/custom_font",
	};
	for (const char *k : k_known_file_settings) {
		if (ps->has_setting(k)) {
			Variant v = ps->get_setting(k);
			if (v.get_type() == Variant::STRING) {
				check_path_setting(k, String(v));
			}
		}
	}

	// All custom property info settings with file hints.
	const HashMap<StringName, PropertyInfo> prop_info(ps->get_custom_property_info());
	for (const KeyValue<StringName, PropertyInfo> &E : prop_info) {
		if (E.value.hint == PROPERTY_HINT_FILE || E.value.hint == PROPERTY_HINT_FILE_PATH || E.value.hint == PROPERTY_HINT_GLOBAL_FILE) {
			Variant v = ps->get_setting(E.key);
			if (v.get_type() == Variant::STRING) {
				check_path_setting(String(E.key), String(v));
			}
		}
	}

	// Autoloads.
	List<PropertyInfo> prop_list;
	ps->get_property_list(&prop_list);
	for (const PropertyInfo &pi : prop_list) {
		if (pi.name.begins_with("autoload/")) {
			Variant v = ps->get_setting(pi.name);
			if (v.get_type() == Variant::STRING) {
				check_path_setting(pi.name, String(v));
			}
		}
	}

	// Translations & translation remaps.
	if (ps->has_setting("internationalization/locale/translations")) {
		PackedStringArray trs = ps->get_setting("internationalization/locale/translations");
		for (const String &tr : trs) {
			check_path_setting("internationalization/locale/translations", tr);
		}
	}
	if (ps->has_setting("internationalization/locale/translation_remaps")) {
		Dictionary remaps = ps->get_setting("internationalization/locale/translation_remaps");
		Array keys = remaps.keys();
		for (int i = 0; i < keys.size(); i++) {
			String key_path = String(keys[i]);
			check_path_setting("internationalization/locale/translation_remaps:" + key_path, key_path);
			PackedStringArray vals = remaps[keys[i]];
			for (const String &v : vals) {
				int colon = v.rfind_char(':');
				String rpath = colon >= 0 ? v.substr(0, colon) : v;
				check_path_setting("internationalization/locale/translation_remaps:" + key_path, rpath);
			}
		}
	}
}

static void collect_project_setting_referenced_paths(HashSet<String> &r_refs) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return;
	}
	auto add_ref = [&](const String &p_raw) {
		if (p_raw.is_empty()) {
			return;
		}
		String stripped = p_raw.begins_with("*") ? p_raw.substr(1) : p_raw;
		String resolved = ResourceUID::ensure_path(stripped);
		if (stripped.begins_with("res://")) {
			r_refs.insert(stripped);
		}
		if (resolved.begins_with("res://")) {
			r_refs.insert(resolved);
		}
	};

	static const char *k_known_file_settings[] = {
		"application/run/main_scene",
		"application/config/icon",
		"application/boot_splash/image",
		"display/mouse_cursor/custom_image",
		"gui/theme/custom",
		"gui/theme/custom_font",
	};
	for (const char *k : k_known_file_settings) {
		if (ps->has_setting(k)) {
			Variant v = ps->get_setting(k);
			if (v.get_type() == Variant::STRING) {
				add_ref(String(v));
			}
		}
	}

	const HashMap<StringName, PropertyInfo> prop_info(ps->get_custom_property_info());
	for (const KeyValue<StringName, PropertyInfo> &E : prop_info) {
		if (E.value.hint == PROPERTY_HINT_FILE || E.value.hint == PROPERTY_HINT_FILE_PATH || E.value.hint == PROPERTY_HINT_GLOBAL_FILE) {
			Variant v = ps->get_setting(E.key);
			if (v.get_type() == Variant::STRING) {
				add_ref(String(v));
			}
		}
	}

	List<PropertyInfo> prop_list;
	ps->get_property_list(&prop_list);
	for (const PropertyInfo &pi : prop_list) {
		if (pi.name.begins_with("autoload/")) {
			Variant v = ps->get_setting(pi.name);
			if (v.get_type() == Variant::STRING) {
				add_ref(String(v));
			}
		}
	}

	if (ps->has_setting("internationalization/locale/translations")) {
		PackedStringArray trs = ps->get_setting("internationalization/locale/translations");
		for (const String &tr : trs) {
			add_ref(tr);
		}
	}
	if (ps->has_setting("internationalization/locale/translation_remaps")) {
		Dictionary remaps = ps->get_setting("internationalization/locale/translation_remaps");
		Array keys = remaps.keys();
		for (int i = 0; i < keys.size(); i++) {
			add_ref(String(keys[i]));
			PackedStringArray vals = remaps[keys[i]];
			for (const String &v : vals) {
				int colon = v.rfind_char(':');
				add_ref(colon >= 0 ? v.substr(0, colon) : v);
			}
		}
	}
}

static Vector<String> update_project_settings_after_move(const HashMap<String, String> &p_file_renames, AuthoringTransaction *p_txn) {
	Vector<String> updated;
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps || p_file_renames.is_empty()) {
		return updated;
	}

	auto remap_value = [&](const String &p_val, String &r_new_val) -> bool {
		if (p_val.is_empty()) {
			return false;
		}
		bool star = p_val.begins_with("*");
		String inner = star ? p_val.substr(1) : p_val;
		if (p_file_renames.has(inner)) {
			r_new_val = (star ? "*" : "") + p_file_renames[inner];
			return true;
		}
		// Keep uid:// intact if the setting already stores a uid:// (since ResourceUID mapping was updated),
		// unless it's a path.
		return false;
	};

	HashSet<String> checked_keys;
	auto try_update_key = [&](const String &p_key) {
		if (checked_keys.has(p_key) || !ps->has_setting(p_key)) {
			return;
		}
		checked_keys.insert(p_key);
		Variant v = ps->get_setting(p_key);
		if (v.get_type() == Variant::STRING) {
			String new_val;
			if (remap_value(String(v), new_val)) {
				if (p_txn && p_txn->is_active()) {
					p_txn->record_project_setting_key(p_key);
				}
				ps->set_setting(p_key, new_val);
				updated.push_back(p_key);
			}
		}
	};

	// Explicit core project.godot file settings.
	try_update_key("application/run/main_scene");
	try_update_key("application/config/icon");
	try_update_key("application/boot_splash/image");
	try_update_key("display/mouse_cursor/custom_image");
	try_update_key("gui/theme/custom");
	try_update_key("gui/theme/custom_font");

	const HashMap<StringName, PropertyInfo> prop_info(ps->get_custom_property_info());
	for (const KeyValue<StringName, PropertyInfo> &E : prop_info) {
		if (E.value.hint == PROPERTY_HINT_FILE || E.value.hint == PROPERTY_HINT_FILE_PATH || E.value.hint == PROPERTY_HINT_GLOBAL_FILE) {
			try_update_key(String(E.key));
		}
	}

	List<PropertyInfo> prop_list;
	ps->get_property_list(&prop_list);
	for (const PropertyInfo &pi : prop_list) {
		if (pi.name.begins_with("autoload/")) {
			try_update_key(pi.name);
		}
	}

	// Translations array.
	if (ps->has_setting("internationalization/locale/translations")) {
		PackedStringArray trs = ps->get_setting("internationalization/locale/translations");
		bool changed = false;
		for (int i = 0; i < trs.size(); i++) {
			String new_val;
			if (remap_value(trs[i], new_val)) {
				trs.write[i] = new_val;
				changed = true;
			}
		}
		if (changed) {
			if (p_txn && p_txn->is_active()) {
				p_txn->record_project_setting_key("internationalization/locale/translations");
			}
			ps->set_setting("internationalization/locale/translations", trs);
			updated.push_back("internationalization/locale/translations");
		}
	}

	// Translation remaps dictionary.
	if (ps->has_setting("internationalization/locale/translation_remaps")) {
		Dictionary remaps = ps->get_setting("internationalization/locale/translation_remaps");
		Dictionary new_remaps;
		bool changed = false;
		Array keys = remaps.keys();
		for (int i = 0; i < keys.size(); i++) {
			String k = String(keys[i]);
			String new_k = k;
			if (p_file_renames.has(k)) {
				new_k = p_file_renames[k];
				changed = true;
			}
			PackedStringArray vals = remaps[keys[i]];
			for (int j = 0; j < vals.size(); j++) {
				int colon = vals[j].rfind_char(':');
				if (colon >= 0) {
					String rp = vals[j].substr(0, colon);
					String loc = vals[j].substr(colon + 1);
					if (p_file_renames.has(rp)) {
						vals.write[j] = p_file_renames[rp] + ":" + loc;
						changed = true;
					}
				}
			}
			new_remaps[new_k] = vals;
		}
		if (changed) {
			if (p_txn && p_txn->is_active()) {
				p_txn->record_project_setting_key("internationalization/locale/translation_remaps");
			}
			ps->set_setting("internationalization/locale/translation_remaps", new_remaps);
			updated.push_back("internationalization/locale/translation_remaps");
		}
	}

	if (!updated.is_empty()) {
		ps->save();
	}
	return updated;
}

static void update_import_sidecar_source_path(const String &p_import_file, const String &p_old_res, const String &p_new_res) {
	if (!FileAccess::exists(p_import_file)) {
		return;
	}
	Ref<FileAccess> fr = FileAccess::open(p_import_file, FileAccess::READ);
	if (fr.is_null()) {
		return;
	}
	String content = fr->get_as_text();
	fr.unref();

	String old_line = "source_file=" + Variant(p_old_res).get_construct_string();
	String new_line = "source_file=" + Variant(p_new_res).get_construct_string();
	if (content.contains(old_line)) {
		content = content.replace(old_line, new_line);
		Ref<FileAccess> fw = FileAccess::open(p_import_file, FileAccess::WRITE);
		if (fw.is_valid()) {
			fw->store_string(content);
		}
	}
}

static String generate_unique_duplicate_path(const String &p_from_res, bool p_is_dir) {
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	String base_dir = p_from_res.get_base_dir();
	String file_name = p_from_res.get_file();

	String candidate;
	int counter = 1;
	while (true) {
		if (p_is_dir) {
			String suffix = (counter == 1) ? "_copy" : vformat("_copy_%d", counter);
			candidate = base_dir == "res://" ? ("res://" + file_name + suffix) : base_dir.path_join(file_name + suffix);
		} else {
			String stem = file_name.get_basename();
			String ext = file_name.get_extension();
			String suffix = (counter == 1) ? "_copy" : vformat("_copy_%d", counter);
			String name = ext.is_empty() ? (stem + suffix) : (stem + suffix + "." + ext);
			candidate = base_dir == "res://" ? ("res://" + name) : base_dir.path_join(name);
		}
		if (!da->file_exists(candidate) && !da->dir_exists(candidate)) {
			return candidate;
		}
		counter++;
	}
}

// Rescued from DependencyEditor::_fix_and_find() — scores candidate paths by reverse directory suffix match.
static String find_best_basename_match(const String &p_missing_res, const Vector<String> &p_all_files) {
	const String target_file = p_missing_res.get_file();
	if (target_file.is_empty()) {
		return String();
	}

	Vector<String> lost_parts = p_missing_res.trim_prefix("res://").split("/");
	lost_parts.reverse();

	String best_path;
	int best_score = -1;

	for (const String &candidate : p_all_files) {
		if (candidate.get_file() != target_file) {
			continue;
		}
		Vector<String> cand_parts = candidate.trim_prefix("res://").split("/");
		cand_parts.reverse();

		int score = 0;
		for (int i = 0; i < lost_parts.size() && i < cand_parts.size(); i++) {
			if (lost_parts[i] == cand_parts[i]) {
				score++;
			}
		}

		if (best_path.is_empty() || score > best_score) {
			best_path = candidate;
			best_score = score;
		}
	}
	return best_path;
}

static bool remove_directory_recursive_bottom_up(const String &p_dir_abs) {
	Ref<DirAccess> da = DirAccess::open(p_dir_abs);
	if (da.is_null()) {
		return false;
	}
	da->set_include_navigational(false);
	da->set_include_hidden(true);
	da->list_dir_begin();

	Vector<String> subdirs;
	Vector<String> files;
	while (true) {
		String item = da->get_next();
		if (item.is_empty()) {
			break;
		}
		String full = p_dir_abs.path_join(item);
		if (da->current_is_dir()) {
			subdirs.push_back(full);
		} else {
			files.push_back(full);
		}
	}
	da->list_dir_end();

	bool ok = true;
	for (const String &f : files) {
		if (DirAccess::remove_absolute(f) != OK) {
			ok = false;
		}
	}
	for (const String &d : subdirs) {
		if (!remove_directory_recursive_bottom_up(d)) {
			ok = false;
		}
	}
	if (DirAccess::remove_absolute(p_dir_abs) != OK) {
		ok = false;
	}
	return ok;
}

} // namespace

FileSystemService *FileSystemService::singleton = nullptr;

FileSystemService::FileSystemService() {
	singleton = this;
}

FileSystemService::~FileSystemService() {
	dep_cache.clear();
	if (singleton == this) {
		singleton = nullptr;
	}
}

void FileSystemService::shutdown() {
	dep_cache.clear();
	if (singleton == this) {
		singleton = nullptr;
	}
}

String FileSystemService::_canonicalize_cache_res_path(const String &p_path) const {
	if (p_path.is_empty()) {
		return String();
	}
	String clean = p_path.replace_char('\\', '/');
	String res;
	if (clean.begins_with("res://")) {
		String rel = clean.trim_prefix("res://").simplify_path();
		while (rel.begins_with("/")) {
			rel = rel.substr(1);
		}
		res = "res://" + rel;
	} else {
		String root = dep_cache.cached_root;
		if (root.is_empty() && ProjectSettings::get_singleton()) {
			root = ProjectSettings::get_singleton()->get_resource_path().replace_char('\\', '/').simplify_path();
		}
		if (!root.is_empty()) {
			String abs = clean.simplify_path();
			String root_slash = root.ends_with("/") ? root : (root + "/");
			if (abs.to_lower().begins_with(root_slash.to_lower())) {
				res = "res://" + abs.substr(root_slash.length());
			}
		}
		if (res.is_empty() && ProjectSettings::get_singleton()) {
			String localized = ProjectSettings::get_singleton()->localize_path(clean);
			if (localized.begins_with("res://")) {
				res = localized;
			}
		}
	}
	if (res.is_empty() || !res.begins_with("res://") || res == "res://") {
		return String();
	}
	// Strip .import / .uid sidecar extensions so mutating a sidecar dirties its base asset.
	if (res.ends_with(".import")) {
		res = res.substr(0, res.length() - 7);
	} else if (res.ends_with(".uid")) {
		res = res.substr(0, res.length() - 4);
	}
	// Ignore hidden / .godot internal paths (e.g. .godot/uid_cache.bin, .godot/.txn_undo/*).
	String rel = res.trim_prefix("res://");
	if (rel.is_empty() || rel.begins_with(".") || rel.contains("/.")) {
		return String();
	}
	return res;
}

void FileSystemService::notify_path_mutated(const String &p_path) {
	if (!singleton || !singleton->dep_cache.initialized || p_path.is_empty()) {
		return;
	}
	String res = singleton->_canonicalize_cache_res_path(p_path);
	if (!res.is_empty()) {
		singleton->dep_cache.dirty_paths.insert(res);
	}
}

void FileSystemService::notify_all_dirty() {
	if (!singleton || !singleton->dep_cache.initialized) {
		return;
	}
	singleton->dep_cache.all_dirty = true;
}

void FileSystemService::_remove_file_from_cache(const String &p_res_path) {
	if (!dep_cache.file_mtime.has(p_res_path)) {
		return;
	}
	dep_cache.file_mtime.erase(p_res_path);
	dep_cache.file_resource_type.erase(p_res_path);

	if (Vector<String> *old_deps = dep_cache.forward_deps.getptr(p_res_path)) {
		for (const String &dep : *old_deps) {
			if (HashSet<String> *owners = dep_cache.reverse_owners.getptr(dep)) {
				owners->erase(p_res_path);
				if (owners->is_empty()) {
					dep_cache.reverse_owners.erase(dep);
				}
			}
		}
		dep_cache.forward_deps.erase(p_res_path);
	}

	String fname = p_res_path.get_file();
	if (!fname.is_empty()) {
		if (Vector<String> *bucket = dep_cache.basename_index.getptr(fname)) {
			bucket->erase(p_res_path);
			if (bucket->is_empty()) {
				dep_cache.basename_index.erase(fname);
			}
		}
	}

	dep_cache.sorted_files_dirty = true;
}

void FileSystemService::_update_file_in_cache(const String &p_res_path, uint64_t p_mtime) {
	if (!should_track_res_file(p_res_path)) {
		_remove_file_from_cache(p_res_path);
		return;
	}

	// Unlink previous outgoing edges before replacing forward_deps.
	if (Vector<String> *old_deps = dep_cache.forward_deps.getptr(p_res_path)) {
		for (const String &dep : *old_deps) {
			if (HashSet<String> *owners = dep_cache.reverse_owners.getptr(dep)) {
				owners->erase(p_res_path);
				if (owners->is_empty()) {
					dep_cache.reverse_owners.erase(dep);
				}
			}
		}
	}

	const bool is_new = !dep_cache.file_mtime.has(p_res_path);
	dep_cache.file_mtime[p_res_path] = p_mtime;
	dep_cache.file_resource_type.erase(p_res_path);

	if (is_new) {
		String fname = p_res_path.get_file();
		if (!fname.is_empty()) {
			Vector<String> &bucket = dep_cache.basename_index[fname];
			if (!bucket.has(p_res_path)) {
				bucket.push_back(p_res_path);
			}
		}
		dep_cache.sorted_files_dirty = true;
	}

	Vector<String> new_deps = get_file_dep_paths(p_res_path);
	dep_cache.forward_deps[p_res_path] = new_deps;
	for (const String &dep : new_deps) {
		dep_cache.reverse_owners[dep].insert(p_res_path);
	}
}

void FileSystemService::_sync_dep_cache(const AuthoringContext &p_ctx) {
	String root = p_ctx.project_root;
	if (root.is_empty() && ProjectSettings::get_singleton()) {
		root = ProjectSettings::get_singleton()->get_resource_path();
	}
	root = root.replace_char('\\', '/').simplify_path();

	// Cold cache or project root switch: full initial population.
	if (!dep_cache.initialized || dep_cache.cached_root != root) {
		dep_cache.clear();
		dep_cache.cached_root = root;
		dep_cache.initialized = true;

		Vector<String> all_files;
		collect_project_files_recursive("res://", all_files, nullptr, false);
		for (const String &f : all_files) {
			uint64_t mtime = FileAccess::get_modified_time(f);
			_update_file_in_cache(f, mtime);
		}
		dep_cache.sorted_files_cache = all_files;
		dep_cache.sorted_files_dirty = false;
		return;
	}

	// Incremental dirty path updates when no full structural rescan is pending.
	if (!dep_cache.all_dirty && !dep_cache.dirty_paths.is_empty()) {
		Vector<String> dirty_list;
		dirty_list.resize(dep_cache.dirty_paths.size());
		int idx = 0;
		for (const String &p : dep_cache.dirty_paths) {
			dirty_list.write[idx++] = p;
		}
		dep_cache.dirty_paths.clear();

		for (int i = 0; i < dirty_list.size(); i++) {
			const String &p = dirty_list[i];
			String p_abs = ProjectSettings::get_singleton() ? ProjectSettings::get_singleton()->globalize_path(p) : p;
			if (DirAccess::dir_exists_absolute(p_abs)) {
				for (int j = i; j < dirty_list.size(); j++) {
					dep_cache.dirty_paths.insert(dirty_list[j]);
				}
				dep_cache.all_dirty = true;
				break;
			}
			if (FileAccess::exists(p) && should_track_res_file(p)) {
				uint64_t mtime = FileAccess::get_modified_time(p);
				_update_file_in_cache(p, mtime);
			} else {
				_remove_file_from_cache(p);
			}
		}
	}

	// Structural refresh: refresh directory listing, drop deleted files, and re-parse ONLY new/dirty/mtime-changed files.
	if (dep_cache.all_dirty) {
		Vector<String> current_files;
		collect_project_files_recursive("res://", current_files, nullptr, false);

		HashSet<String> current_set;
		for (const String &f : current_files) {
			current_set.insert(f);
		}

		Vector<String> to_remove;
		for (const KeyValue<String, uint64_t> &E : dep_cache.file_mtime) {
			if (!current_set.has(E.key)) {
				to_remove.push_back(E.key);
			}
		}
		for (const String &rem : to_remove) {
			_remove_file_from_cache(rem);
		}

		for (const String &f : current_files) {
			uint64_t mtime = FileAccess::get_modified_time(f);
			const uint64_t *old_mtime = dep_cache.file_mtime.getptr(f);
			if (!old_mtime || *old_mtime != mtime || dep_cache.dirty_paths.has(f)) {
				_update_file_in_cache(f, mtime);
			}
		}

		dep_cache.dirty_paths.clear();
		dep_cache.all_dirty = false;
		dep_cache.sorted_files_cache = current_files;
		dep_cache.sorted_files_dirty = false;
	}
}

String FileSystemService::_get_cached_resource_type(const String &p_res_path) {
	const String *cached = dep_cache.file_resource_type.getptr(p_res_path);
	if (cached) {
		return *cached;
	}
	String rtype = ResourceLoader::get_resource_type(p_res_path);
	dep_cache.file_resource_type[p_res_path] = rtype;
	return rtype;
}

Vector<AuthoringCommandSpec> FileSystemService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	// fs.move
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.move";
		s.summary = "Reference-safe move of a file or directory (moves .import/.uid sidecars, preserves UIDs, rewrites .tscn/.tres dependencies and project.godot settings).";
		Dictionary props;
		props["from"] = string_prop("Source res:// path (file or directory).");
		props["to"] = string_prop("Destination res:// path.");
		props["overwrite"] = boolean_prop("Overwrite existing destination file if present (default false).");
		s.args_schema = object(props, req("from", "to"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// fs.rename
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.rename";
		s.summary = "Reference-safe rename of a file or directory (preserves UIDs, updates .tscn/.tres dependencies and project.godot settings).";
		Dictionary props;
		props["path"] = string_prop("Source res:// path to rename.");
		props["new_name"] = string_prop("New filename or folder name within the same parent directory.");
		props["to"] = string_prop("Optional full destination res:// path (alternative to new_name).");
		props["overwrite"] = boolean_prop("Overwrite existing destination if present (default false).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// fs.remove
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.remove";
		s.summary = "Dependency-checked removal of a file or directory (refuses if referenced unless force=true; cleans .import, .uid, and .godot/imported/* artifacts).";
		Dictionary props;
		props["path"] = string_prop("res:// path of file or directory to delete.");
		props["paths"] = array_prop(string_prop(), "Optional array of res:// paths to delete together.");
		props["force"] = boolean_prop("Force deletion even if referenced by other files or project.godot (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// fs.duplicate
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.duplicate";
		s.summary = "Duplicate a file or directory with fresh UIDs and internal dependency remapping.";
		Dictionary props;
		props["from"] = string_prop("Source res:// path to duplicate.");
		props["to"] = string_prop("Optional destination res:// path (auto-generated if omitted).");
		props["overwrite"] = boolean_prop("Overwrite existing destination if present (default false).");
		props["deterministic_uid"] = boolean_prop("Assign deterministic SHA-256 UID to duplicated asset(s) (default true).");
		s.args_schema = object(props, req("from"));
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// fs.deps
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.deps";
		s.summary = "List outgoing dependencies of a file (with UID resolution and broken-link detection).";
		Dictionary props;
		props["path"] = string_prop("res:// path of the resource or scene.");
		props["recursive"] = boolean_prop("Traverse transitive dependencies (default false).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);
	}

	// fs.owners
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.owners";
		s.summary = "List all files and project.godot settings that reference a given asset (reverse dependency graph).";
		Dictionary props;
		props["path"] = string_prop("res:// path of the target asset.");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);
	}

	// fs.fix_deps
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.fix_deps";
		s.summary = "Repair broken resource paths in one file or the entire project via UID lookup and basename/path similarity matching.";
		Dictionary props;
		props["path"] = string_prop("Optional res:// file to repair (repairs entire project if omitted).");
		props["dry_run"] = boolean_prop("Preview repairs without writing files (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// fs.orphans
	{
		AuthoringCommandSpec s;
		s.cmd = "fs.orphans";
		s.summary = "List unreferenced (orphan) assets not referenced by any other file or project.godot.";
		Dictionary props;
		props["dir"] = string_prop("Directory scope to report orphans under (default 'res://').");
		props["exclude_root_scenes"] = boolean_prop("Exclude project.godot referenced roots such as main_scene/autoloads/icon (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		s.mutates_project = false;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult FileSystemService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (p_cmd == "fs.move") {
		return _cmd_move(p_args, p_ctx);
	}
	if (p_cmd == "fs.rename") {
		return _cmd_rename(p_args, p_ctx);
	}
	if (p_cmd == "fs.remove") {
		return _cmd_remove(p_args, p_ctx);
	}
	if (p_cmd == "fs.duplicate") {
		return _cmd_duplicate(p_args, p_ctx);
	}
	if (p_cmd == "fs.deps") {
		return _cmd_deps(p_args, p_ctx);
	}
	if (p_cmd == "fs.owners") {
		return _cmd_owners(p_args, p_ctx);
	}
	if (p_cmd == "fs.fix_deps") {
		return _cmd_fix_deps(p_args, p_ctx);
	}
	if (p_cmd == "fs.orphans") {
		return _cmd_orphans(p_args, p_ctx);
	}
	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, "Unknown filesystem command: " + p_cmd);
}

AuthoringOpResult FileSystemService::_do_move(const String &p_from_raw, const String &p_to_raw, bool p_overwrite, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	String from = AssetService::canonicalize_res_path(p_from_raw, p_ctx);
	String to = AssetService::canonicalize_res_path(p_to_raw, p_ctx);

	if (from.is_empty() || !from.begins_with("res://")) {
		return AuthoringOpResult::failure("INVALID_ARGS", p_from_raw, "Source path must be a valid res:// path.");
	}
	if (to.is_empty() || !to.begins_with("res://")) {
		return AuthoringOpResult::failure("INVALID_ARGS", p_to_raw, "Destination path must be a valid res:// path.");
	}
	if (is_protected_res_path(from) || is_protected_res_path(to)) {
		return AuthoringOpResult::failure("INVALID_ARGS", from, "Cannot move/rename protected root, project.godot, or .godot paths.");
	}
	if (from == to) {
		Dictionary noop;
		noop["from"] = from;
		noop["to"] = to;
		noop["moved_files"] = Dictionary();
		noop["updated_owners"] = Array();
		noop["updated_settings"] = Array();
		noop["preserved_uids"] = Dictionary();
		return AuthoringOpResult::success(noop);
	}

	const String from_abs = ProjectSettings::get_singleton()->globalize_path(from);
	const String to_abs = ProjectSettings::get_singleton()->globalize_path(to);

	const bool is_file = FileAccess::exists(from_abs);
	const bool is_dir = !is_file && DirAccess::dir_exists_absolute(from_abs);
	if (!is_file && !is_dir) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", from, vformat("Source path does not exist: '%s'.", from));
	}

	if (is_dir) {
		String from_prefix = from.ends_with("/") ? from : (from + "/");
		String to_prefix = to.ends_with("/") ? to : (to + "/");
		if (to_prefix.begins_with(from_prefix)) {
			return AuthoringOpResult::failure("INVALID_ARGS", to, vformat("Cannot move directory '%s' into itself ('%s').", from, to));
		}
	}

	const bool dst_exists = FileAccess::exists(to_abs) || DirAccess::dir_exists_absolute(to_abs);
	if (dst_exists && !p_overwrite) {
		return AuthoringOpResult::failure("ALREADY_EXISTS", to, vformat("Destination already exists: '%s' (pass overwrite=true to replace).", to));
	}
	if (dst_exists && is_dir) {
		return AuthoringOpResult::failure("ALREADY_EXISTS", to, vformat("Cannot overwrite existing directory destination: '%s'.", to));
	}

	// Build complete file rename map BEFORE touching disk.
	HashMap<String, String> file_renames;
	HashSet<String> old_files_set;
	HashMap<String, ResourceUID::ID> preserved_uids;

	if (is_file) {
		file_renames[from] = to;
		old_files_set.insert(from);
		ResourceUID::ID uid = resolve_existing_uid(from);
		if (uid != ResourceUID::INVALID_ID) {
			preserved_uids[from] = uid;
		}
	} else {
		Vector<String> dir_files;
		collect_project_files_recursive(from, dir_files, nullptr, false);
		String from_prefix = from.ends_with("/") ? from : (from + "/");
		String to_prefix = to.ends_with("/") ? to : (to + "/");
		for (const String &old_f : dir_files) {
			String new_f = to_prefix + old_f.trim_prefix(from_prefix);
			file_renames[old_f] = new_f;
			old_files_set.insert(old_f);
			ResourceUID::ID uid = resolve_existing_uid(old_f);
			if (uid != ResourceUID::INVALID_ID) {
				preserved_uids[old_f] = uid;
			}
		}
	}

	// Query incremental reverse-dependency graph BEFORE move to discover every referencing owner.
	_sync_dep_cache(p_ctx);

	HashSet<String> file_owners;
	for (const String &old_f : old_files_set) {
		if (const HashSet<String> *owners = dep_cache.reverse_owners.getptr(old_f)) {
			for (const String &owner : *owners) {
				file_owners.insert(owner);
			}
		}
	}

	// Snapshot everything in AuthoringTransaction BEFORE mutating disk.
	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		AuthoringTransaction &txn = p_ctx.session->transaction();
		txn.snapshot_uid_cache();
		AssetService::record_dir_chain_creation(txn, to_abs.get_base_dir());
		if (is_dir) {
			AssetService::record_dir_chain_creation(txn, to_abs);
		}
		for (const KeyValue<String, String> &kv : file_renames) {
			txn.record_file_mutation(kv.key);
			txn.record_file_mutation(kv.key + ".import");
			txn.record_file_mutation(kv.key + ".uid");
			txn.record_file_creation(kv.value);
			txn.record_file_creation(kv.value + ".import");
			txn.record_file_creation(kv.value + ".uid");
			txn.record_resource_cache_touch(kv.key);
			txn.record_resource_cache_touch(kv.value);
		}
		for (const String &owner : file_owners) {
			String owner_target = file_renames.has(owner) ? file_renames[owner] : owner;
			txn.record_file_mutation(owner);
			txn.record_file_mutation(owner_target);
			txn.record_resource_cache_touch(owner);
			txn.record_resource_cache_touch(owner_target);
		}
	}

	// Ensure destination parent directory exists.
	String dst_parent_abs = to_abs.get_base_dir();
	if (!DirAccess::dir_exists_absolute(dst_parent_abs)) {
		Error derr = DirAccess::make_dir_recursive_absolute(dst_parent_abs);
		if (derr != OK) {
			return AuthoringOpResult::failure("IO_ERROR", to, vformat("Failed to create parent directory '%s' (err=%d).", dst_parent_abs, int(derr)));
		}
	}

	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	if (is_file && dst_exists && p_overwrite) {
		da->remove(to);
		if (FileAccess::exists(to + ".import")) {
			da->remove(to + ".import");
		}
		if (FileAccess::exists(to + ".uid")) {
			da->remove(to + ".uid");
		}
	}

	Error rename_err = da->rename(from, to);
	if (rename_err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", from, vformat("Failed to move '%s' -> '%s' (err=%d).", from, to, int(rename_err)));
	}

	// Move sidecars (.import and .uid) for single-file moves; for directory moves, sidecars moved with the directory.
	if (is_file) {
		if (FileAccess::exists(from + ".import")) {
			Error ierr = da->rename(from + ".import", to + ".import");
			if (ierr != OK) {
				return AuthoringOpResult::failure("IO_ERROR", from + ".import", vformat("Failed to move sidecar '%s.import' (err=%d).", from, int(ierr)));
			}
		}
		if (FileAccess::exists(from + ".uid")) {
			Error uerr = da->rename(from + ".uid", to + ".uid");
			if (uerr != OK) {
				return AuthoringOpResult::failure("IO_ERROR", from + ".uid", vformat("Failed to move sidecar '%s.uid' (err=%d).", from, int(uerr)));
			}
		}
	}

	// Update source_file in moved .import sidecars and preserve ResourceUID mappings.
	ResourceUID *ruid = ResourceUID::get_singleton();
	Dictionary preserved_uids_json;
	for (const KeyValue<String, String> &kv : file_renames) {
		const String &old_f = kv.key;
		const String &new_f = kv.value;

		if (FileAccess::exists(new_f + ".import")) {
			update_import_sidecar_source_path(new_f + ".import", old_f, new_f);
		}

		if (preserved_uids.has(old_f) && ruid) {
			ResourceUID::ID uid = preserved_uids[old_f];
			if (ruid->has_id(uid)) {
				ruid->set_id(uid, new_f);
			} else {
				ruid->add_id(uid, new_f);
			}
			preserved_uids_json[new_f] = ruid->id_to_text(uid);
		}
	}

	// Update ResourceCache paths for any loaded resources (rescued from FileSystemDock::_update_resource_paths_after_move).
	{
		List<Ref<Resource>> cached;
		ResourceCache::get_cached_resources(&cached);
		for (Ref<Resource> &r : cached) {
			String base_path = r->get_path();
			String extra_path;
			int sep_pos = base_path.find("::");
			if (sep_pos >= 0) {
				extra_path = base_path.substr(sep_pos);
				base_path = base_path.substr(0, sep_pos);
			}
			if (file_renames.has(base_path)) {
				r->set_path(file_renames[base_path] + extra_path, true);
			}
		}
	}

	// Update EditorFileSystem state so ResourceSaver::get_resource_id_for_path sees new paths + preserved UIDs.
	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	if (efs) {
		for (const KeyValue<String, String> &kv : file_renames) {
			efs->move_group_file(kv.key, kv.value);
		}
		if (is_dir) {
			efs->scan();
		} else {
			Vector<String> files_to_update;
			for (const KeyValue<String, String> &kv : file_renames) {
				files_to_update.push_back(kv.key);
				files_to_update.push_back(kv.value);
			}
			efs->update_files(files_to_update);
		}
	}

	// Rewrite referencing dependencies across all owners (.tscn/.tres/.scn/.res).
	Array updated_owners;
	for (const String &owner : file_owners) {
		String owner_target = file_renames.has(owner) ? file_renames[owner] : owner;
		if (!FileAccess::exists(owner_target)) {
			continue;
		}
		Error dep_err = ResourceLoader::rename_dependencies(owner_target, file_renames);
		if (dep_err != OK) {
			return AuthoringOpResult::failure("IO_ERROR", owner_target, vformat("Failed to update dependencies in '%s' (err=%d).", owner_target, int(dep_err)));
		}
		updated_owners.push_back(owner_target);
		if (efs) {
			efs->update_file(owner_target);
		}
		if (p_ctx.session) {
			p_ctx.session->invalidate_scene_cache(owner_target);
		}
	}

	// Update open scenes in session if moved.
	if (p_ctx.session) {
		for (const KeyValue<String, String> &kv : file_renames) {
			if (p_ctx.session->has_open_scene(kv.key)) {
				p_ctx.session->close_scene(kv.key);
			}
		}
	}

	// Update project.godot settings (run/main_scene, [autoload], icon, FILE settings, translations).
	AuthoringTransaction *txn_ptr = (p_ctx.session && p_ctx.session->transaction().is_active()) ? &p_ctx.session->transaction() : nullptr;
	Vector<String> updated_settings_vec = update_project_settings_after_move(file_renames, txn_ptr);
	Array updated_settings;
	for (const String &sk : updated_settings_vec) {
		updated_settings.push_back(sk);
	}

	// Final UID cache persist.
	if (ruid) {
		ruid->save_to_cache();
	}

	// Mark moved files and rewritten owners dirty in the incremental dependency graph cache.
	for (const KeyValue<String, String> &kv : file_renames) {
		notify_path_mutated(kv.key);
		notify_path_mutated(kv.value);
	}
	for (const String &owner : file_owners) {
		String owner_target = file_renames.has(owner) ? file_renames[owner] : owner;
		notify_path_mutated(owner_target);
	}

	Dictionary moved_files_json;
	for (const KeyValue<String, String> &kv : file_renames) {
		moved_files_json[kv.key] = kv.value;
	}

	Dictionary res;
	res["from"] = from;
	res["to"] = to;
	res["is_dir"] = is_dir;
	res["moved_files"] = moved_files_json;
	res["updated_owners"] = updated_owners;
	res["updated_settings"] = updated_settings;
	res["preserved_uids"] = preserved_uids_json;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_move(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String from = p_args.get("from", "");
	const String to = p_args.get("to", "");
	const bool overwrite = p_args.has("overwrite") ? bool(p_args["overwrite"]) : false;
	return _do_move(from, to, overwrite, p_ctx);
}

AuthoringOpResult FileSystemService::_cmd_rename(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const String path_raw = p_args.get("path", "");
	const String path = AssetService::canonicalize_res_path(path_raw, p_ctx);
	if (path.is_empty() || !path.begins_with("res://") || path == "res://") {
		return AuthoringOpResult::failure("INVALID_ARGS", path_raw, "Valid 'path' inside res:// is required.");
	}

	String to = p_args.get("to", "");
	if (to.is_empty()) {
		String new_name = String(p_args.get("new_name", "")).strip_edges();
		if (new_name.is_empty()) {
			return AuthoringOpResult::failure("INVALID_ARGS", "new_name", "Provide 'new_name' or 'to'.");
		}
		if (new_name.begins_with("res://")) {
			to = new_name;
		} else {
			if (new_name.contains("/") || new_name.contains("\\")) {
				return AuthoringOpResult::failure("INVALID_ARGS", "new_name", "'new_name' must be a filename/folder name without path separators (use 'to' or 'fs.move' for path moves).");
			}
			String base = path.get_base_dir();
			to = (base == "res://" || base.is_empty()) ? ("res://" + new_name) : base.path_join(new_name);
		}
	}

	const bool overwrite = p_args.has("overwrite") ? bool(p_args["overwrite"]) : false;
	return _do_move(path, to, overwrite, p_ctx);
}

AuthoringOpResult FileSystemService::_cmd_remove(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	Vector<String> targets;
	if (p_args.has("paths") && p_args["paths"].get_type() == Variant::ARRAY) {
		Array arr = p_args["paths"];
		for (int i = 0; i < arr.size(); i++) {
			String p = AssetService::canonicalize_res_path(String(arr[i]), p_ctx);
			if (!p.is_empty()) {
				targets.push_back(p);
			}
		}
	}
	if (p_args.has("path")) {
		String p = AssetService::canonicalize_res_path(String(p_args["path"]), p_ctx);
		if (!p.is_empty() && !targets.has(p)) {
			targets.push_back(p);
		}
	}

	if (targets.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "fs.remove", "Provide 'path' or non-empty 'paths'.");
	}

	const bool force = p_args.has("force") ? bool(p_args["force"]) : false;

	HashSet<String> remove_files;
	Vector<String> remove_files_ordered;
	Vector<String> remove_dirs_ordered;

	for (const String &t : targets) {
		if (is_protected_res_path(t)) {
			return AuthoringOpResult::failure("INVALID_ARGS", t, vformat("Cannot remove protected path: '%s'.", t));
		}
		String abs = ProjectSettings::get_singleton()->globalize_path(t);
		if (FileAccess::exists(abs)) {
			if (!remove_files.has(t)) {
				remove_files.insert(t);
				remove_files_ordered.push_back(t);
			}
		} else if (DirAccess::dir_exists_absolute(abs)) {
			Vector<String> sub_files;
			collect_project_files_recursive(t, sub_files, nullptr, false);
			for (const String &sf : sub_files) {
				if (!remove_files.has(sf)) {
					remove_files.insert(sf);
					remove_files_ordered.push_back(sf);
				}
			}
			remove_dirs_ordered.push_back(t);
		} else {
			return AuthoringOpResult::failure("FILE_NOT_FOUND", t, vformat("Path does not exist: '%s'.", t));
		}
	}

	// Dependency check: query incremental reverse-dependency graph for external referencing owners.
	_sync_dep_cache(p_ctx);

	Array referencing_owners;
	HashSet<String> seen_owner_pairs;
	Vector<String> candidate_owners;
	HashSet<String> candidate_owners_set;
	for (const String &dep : remove_files_ordered) {
		if (const HashSet<String> *owners = dep_cache.reverse_owners.getptr(dep)) {
			for (const String &owner : *owners) {
				if (!remove_files.has(owner) && !candidate_owners_set.has(owner)) {
					candidate_owners_set.insert(owner);
					candidate_owners.push_back(owner);
				}
			}
		}
	}
	candidate_owners.sort();

	for (const String &proj_file : candidate_owners) {
		const Vector<String> *deps = dep_cache.forward_deps.getptr(proj_file);
		if (!deps) {
			continue;
		}
		for (const String &dep : *deps) {
			if (remove_files.has(dep)) {
				String pair_key = proj_file + "->" + dep;
				if (!seen_owner_pairs.has(pair_key)) {
					seen_owner_pairs.insert(pair_key);
					Dictionary o;
					o["owner"] = proj_file;
					o["dependency"] = dep;
					o["owner_type"] = _get_cached_resource_type(proj_file);
					referencing_owners.push_back(o);
				}
			}
		}
	}

	Vector<String> setting_owners_vec;
	find_project_setting_owners(remove_files, setting_owners_vec);
	Array referencing_settings;
	for (const String &s : setting_owners_vec) {
		referencing_settings.push_back(s);
	}

	if ((!referencing_owners.is_empty() || !referencing_settings.is_empty()) && !force) {
		Dictionary details;
		details["referencing_owners"] = referencing_owners;
		details["referencing_settings"] = referencing_settings;
		details["force_required"] = true;
		String target_str = targets.size() == 1 ? targets[0] : vformat("%d paths", targets.size());
		return AuthoringOpResult::failure(
				"DEPENDENCY_CONFLICT",
				target_str,
				vformat("Refusing to remove '%s': referenced by %d file(s) and %d project setting(s). Pass force=true to override.", target_str, referencing_owners.size(), referencing_settings.size()),
				details);
	}

	// Collect all sidecar & .godot/imported/* artifacts before deleting.
	ResourceFormatImporter *rfi = ResourceFormatImporter::get_singleton();
	Vector<String> artifacts_to_remove;
	HashSet<String> artifacts_set;
	auto add_artifact = [&](const String &p_art) {
		if (!p_art.is_empty() && FileAccess::exists(p_art) && !artifacts_set.has(p_art)) {
			artifacts_set.insert(p_art);
			artifacts_to_remove.push_back(p_art);
		}
	};

	for (const String &f : remove_files_ordered) {
		if (FileAccess::exists(f + ".import")) {
			List<String> internal_paths;
			if (rfi) {
				rfi->get_internal_resource_path_list(f, &internal_paths);
				for (const String &ip : internal_paths) {
					add_artifact(ip);
				}
				add_artifact(rfi->get_import_base_path(f) + ".md5");
			}
			add_artifact(f + ".import");
		}
		add_artifact(f + ".uid");
	}

	// Snapshot everything in AuthoringTransaction BEFORE deleting.
	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		AuthoringTransaction &txn = p_ctx.session->transaction();
		txn.snapshot_uid_cache();
		for (const String &f : remove_files_ordered) {
			txn.record_file_deletion(f);
			txn.record_resource_cache_touch(f);
		}
		for (const String &art : artifacts_to_remove) {
			txn.record_file_deletion(art);
		}
		// Also snapshot any hidden/non-standard files inside directories being removed.
		for (const String &d : remove_dirs_ordered) {
			Vector<String> all_dir_files;
			collect_project_files_recursive(d, all_dir_files, nullptr, true);
			for (const String &df : all_dir_files) {
				txn.record_file_deletion(df);
			}
		}
	}

	// Remove UIDs from ResourceUID.
	ResourceUID *ruid = ResourceUID::get_singleton();
	for (const String &f : remove_files_ordered) {
		ResourceUID::ID uid = resolve_existing_uid(f);
		if (uid != ResourceUID::INVALID_ID && ruid && ruid->has_id(uid)) {
			ruid->remove_id(uid);
		}
		if (p_ctx.session && p_ctx.session->has_open_scene(f)) {
			p_ctx.session->close_scene(f);
		}
	}

	// Delete artifacts, files, and directories.
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_RESOURCES);
	Array removed_artifacts_json;
	for (const String &art : artifacts_to_remove) {
		if (FileAccess::exists(art)) {
			da->remove(art);
			removed_artifacts_json.push_back(art);
		}
	}

	Array removed_files_json;
	for (const String &f : remove_files_ordered) {
		if (FileAccess::exists(f)) {
			Error rerr = da->remove(f);
			if (rerr != OK) {
				return AuthoringOpResult::failure("IO_ERROR", f, vformat("Failed to remove file '%s' (err=%d).", f, int(rerr)));
			}
		}
		removed_files_json.push_back(f);
	}

	Array removed_dirs_json;
	for (const String &d : remove_dirs_ordered) {
		String d_abs = ProjectSettings::get_singleton()->globalize_path(d);
		if (DirAccess::dir_exists_absolute(d_abs)) {
			if (!remove_directory_recursive_bottom_up(d_abs)) {
				return AuthoringOpResult::failure("IO_ERROR", d, vformat("Failed to remove directory '%s'.", d));
			}
		}
		removed_dirs_json.push_back(d);
	}

	if (ruid) {
		ruid->save_to_cache();
	}
	if (EditorFileSystem::get_singleton()) {
		if (!remove_dirs_ordered.is_empty()) {
			EditorFileSystem::get_singleton()->scan();
		} else {
			EditorFileSystem::get_singleton()->update_files(remove_files_ordered);
		}
	}

	for (const String &f : remove_files_ordered) {
		notify_path_mutated(f);
	}
	if (!remove_dirs_ordered.is_empty()) {
		notify_all_dirty();
	}

	Dictionary res;
	res["removed_files"] = removed_files_json;
	res["removed_dirs"] = removed_dirs_json;
	res["removed_artifacts"] = removed_artifacts_json;
	res["force"] = force;
	res["broken_owners"] = referencing_owners;
	res["broken_settings"] = referencing_settings;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_duplicate(const Dictionary &p_args, AuthoringContext &p_ctx) {
	const bool deterministic_uid = p_args.has("deterministic_uid") ? bool(p_args["deterministic_uid"]) : true;
	AssetService::ensure_environment_ready(p_ctx, deterministic_uid);

	const String from_raw = p_args.get("from", "");
	const String from = AssetService::canonicalize_res_path(from_raw, p_ctx);
	if (from.is_empty() || !from.begins_with("res://") || is_protected_res_path(from)) {
		return AuthoringOpResult::failure("INVALID_ARGS", from_raw, "Valid non-protected 'from' res:// path is required.");
	}

	const String from_abs = ProjectSettings::get_singleton()->globalize_path(from);
	const bool is_file = FileAccess::exists(from_abs);
	const bool is_dir = !is_file && DirAccess::dir_exists_absolute(from_abs);
	if (!is_file && !is_dir) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", from, vformat("Source path does not exist: '%s'.", from));
	}

	String to_raw = p_args.get("to", "");
	String to = to_raw.is_empty() ? generate_unique_duplicate_path(from, is_dir) : AssetService::canonicalize_res_path(to_raw, p_ctx);
	if (to.is_empty() || !to.begins_with("res://") || is_protected_res_path(to)) {
		return AuthoringOpResult::failure("INVALID_ARGS", to_raw, "Valid non-protected 'to' res:// path is required.");
	}
	if (to == from) {
		return AuthoringOpResult::failure("INVALID_ARGS", to, "Destination path cannot be identical to source path.");
	}
	if (is_dir) {
		String from_prefix = from.ends_with("/") ? from : (from + "/");
		String to_prefix = to.ends_with("/") ? to : (to + "/");
		if (to_prefix.begins_with(from_prefix)) {
			return AuthoringOpResult::failure("INVALID_ARGS", to, "Cannot duplicate directory into itself.");
		}
	}

	const bool overwrite = p_args.has("overwrite") ? bool(p_args["overwrite"]) : false;
	const String to_abs = ProjectSettings::get_singleton()->globalize_path(to);
	if ((FileAccess::exists(to_abs) || DirAccess::dir_exists_absolute(to_abs)) && !overwrite) {
		return AuthoringOpResult::failure("ALREADY_EXISTS", to, vformat("Destination already exists: '%s'.", to));
	}

	HashMap<String, String> copy_map;
	if (is_file) {
		copy_map[from] = to;
	} else {
		Vector<String> dir_files;
		collect_project_files_recursive(from, dir_files, nullptr, false);
		String from_prefix = from.ends_with("/") ? from : (from + "/");
		String to_prefix = to.ends_with("/") ? to : (to + "/");
		for (const String &f : dir_files) {
			copy_map[f] = to_prefix + f.trim_prefix(from_prefix);
		}
	}

	// Snapshot destination paths in AuthoringTransaction.
	if (p_ctx.session && p_ctx.session->transaction().is_active()) {
		AuthoringTransaction &txn = p_ctx.session->transaction();
		txn.snapshot_uid_cache();
		AssetService::record_dir_chain_creation(txn, to_abs.get_base_dir());
		if (is_dir) {
			AssetService::record_dir_chain_creation(txn, to_abs);
		}
		for (const KeyValue<String, String> &kv : copy_map) {
			String dst_dir = ProjectSettings::get_singleton()->globalize_path(kv.value).get_base_dir();
			AssetService::record_dir_chain_creation(txn, dst_dir);
			txn.record_file_creation(kv.value);
			txn.record_file_creation(kv.value + ".import");
			txn.record_file_creation(kv.value + ".uid");
			txn.record_resource_cache_touch(kv.value);
		}
	}

	ResourceUID *ruid = ResourceUID::get_singleton();
	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	Dictionary duplicated_files_json;
	Dictionary new_uids_json;
	Vector<String> files_to_reimport;

	for (const KeyValue<String, String> &kv : copy_map) {
		const String &src_f = kv.key;
		const String &dst_f = kv.value;

		String dst_dir_abs = ProjectSettings::get_singleton()->globalize_path(dst_f).get_base_dir();
		if (!DirAccess::dir_exists_absolute(dst_dir_abs)) {
			DirAccess::make_dir_recursive_absolute(dst_dir_abs);
		}

		String copy_err;
		if (!copy_file_bytes(src_f, dst_f, copy_err)) {
			return AuthoringOpResult::failure("IO_ERROR", dst_f, copy_err);
		}

		ResourceUID::ID new_uid = ResourceUID::INVALID_ID;
		if (FileAccess::exists(src_f + ".import")) {
			Ref<ConfigFile> cf;
			cf.instantiate();
			if (cf->load(src_f + ".import") == OK) {
				String imp_name = cf->get_value("remap", "importer", "");
				if (imp_name == "keep" || imp_name == "skip") {
					copy_file_bytes(src_f + ".import", dst_f + ".import", copy_err);
				} else {
					new_uid = deterministic_uid ? AssetService::compute_deterministic_uid(dst_f) : ruid->create_id_for_path(dst_f);
					cf->set_value("remap", "uid", ruid->id_to_text(new_uid));
					cf->set_value("deps", "source_file", dst_f);
					cf->save(dst_f + ".import");
					if (ruid->has_id(new_uid)) {
						ruid->set_id(new_uid, dst_f);
					} else {
						ruid->add_id(new_uid, dst_f);
					}
					files_to_reimport.push_back(dst_f);
				}
			}
		} else if (FileAccess::exists(src_f + ".uid") || ResourceLoader::should_create_uid_file(dst_f)) {
			new_uid = deterministic_uid ? AssetService::compute_deterministic_uid(dst_f) : ruid->create_id_for_path(dst_f);
			Ref<FileAccess> uf = FileAccess::open(dst_f + ".uid", FileAccess::WRITE);
			if (uf.is_valid()) {
				uf->store_line(ruid->id_to_text(new_uid));
			}
			if (ruid->has_id(new_uid)) {
				ruid->set_id(new_uid, dst_f);
			} else {
				ruid->add_id(new_uid, dst_f);
			}
		} else if (ResourceLoader::get_resource_uid(src_f) != ResourceUID::INVALID_ID) {
			new_uid = deterministic_uid ? AssetService::compute_deterministic_uid(dst_f) : ruid->create_id_for_path(dst_f);
			if (ruid->has_id(new_uid)) {
				ruid->set_id(new_uid, dst_f);
			} else {
				ruid->add_id(new_uid, dst_f);
			}
			ResourceSaver::set_uid(dst_f, new_uid);
		}

		duplicated_files_json[src_f] = dst_f;
		if (new_uid != ResourceUID::INVALID_ID && ruid) {
			new_uids_json[dst_f] = ruid->id_to_text(new_uid);
		}
	}

	// Remap internal dependencies within duplicated directories.
	if (is_dir && copy_map.size() > 1) {
		for (const KeyValue<String, String> &kv : copy_map) {
			ResourceLoader::rename_dependencies(kv.value, copy_map);
		}
	}

	// Reimport duplicated imported assets so they get independent .godot/imported/* artifacts.
	if (efs) {
		if (is_dir) {
			efs->scan();
		} else {
			for (const KeyValue<String, String> &kv : copy_map) {
				efs->update_file(kv.value);
			}
		}
		for (const String &rf : files_to_reimport) {
			if (p_ctx.session && p_ctx.session->transaction().is_active()) {
				String base_path = ResourceFormatImporter::get_singleton()->get_import_base_path(rf);
				p_ctx.session->transaction().record_file_creation(base_path + ".md5");
				Ref<ResourceImporter> imp = ResourceFormatImporter::get_singleton()->get_importer_by_file(rf);
				if (imp.is_valid() && !imp->get_save_extension().is_empty()) {
					p_ctx.session->transaction().record_file_creation(base_path + "." + imp->get_save_extension());
				}
			}
			efs->reimport_single_file(rf, HashMap<StringName, Variant>(), String(), true);
		}
	}

	if (ruid) {
		ruid->save_to_cache();
	}

	for (const KeyValue<String, String> &kv : copy_map) {
		notify_path_mutated(kv.value);
	}

	Dictionary res;
	res["from"] = from;
	res["to"] = to;
	res["is_dir"] = is_dir;
	res["duplicated_files"] = duplicated_files_json;
	res["new_uids"] = new_uids_json;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_deps(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	const String res_path = AssetService::canonicalize_res_path(p_args.get("path", ""), p_ctx);
	if (res_path.is_empty() || !FileAccess::exists(res_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("File not found: '%s'.", res_path));
	}

	const bool recursive = p_args.has("recursive") ? bool(p_args["recursive"]) : false;
	int broken_count = 0;
	Array deps = AssetService::collect_dependencies_array(res_path, recursive, &broken_count);

	Dictionary res;
	res["path"] = res_path;
	res["count"] = deps.size();
	res["broken_count"] = broken_count;
	res["dependencies"] = deps;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_owners(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	const String res_path = AssetService::canonicalize_res_path(p_args.get("path", ""), p_ctx);
	if (res_path.is_empty() || !res_path.begins_with("res://")) {
		return AuthoringOpResult::failure("INVALID_ARGS", p_args.get("path", ""), "Valid 'path' inside res:// is required.");
	}

	HashSet<String> target_set;
	target_set.insert(res_path);

	_sync_dep_cache(p_ctx);

	Vector<String> owner_paths;
	if (const HashSet<String> *owner_set = dep_cache.reverse_owners.getptr(res_path)) {
		owner_paths.reserve(owner_set->size());
		for (const String &proj_file : *owner_set) {
			if (proj_file != res_path) {
				owner_paths.push_back(proj_file);
			}
		}
		owner_paths.sort();
	}

	Array owners;
	for (const String &proj_file : owner_paths) {
		Dictionary o;
		o["path"] = proj_file;
		o["type"] = _get_cached_resource_type(proj_file);
		owners.push_back(o);
	}

	Vector<String> setting_owners_vec;
	find_project_setting_owners(target_set, setting_owners_vec);
	Array project_settings;
	for (const String &s : setting_owners_vec) {
		project_settings.push_back(s);
	}

	Dictionary res;
	res["path"] = res_path;
	res["count"] = owners.size() + project_settings.size();
	res["owners"] = owners;
	res["project_settings"] = project_settings;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_fix_deps(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	const bool dry_run = (p_args.has("dry_run") ? bool(p_args["dry_run"]) : false) || p_ctx.dry_run;

	_sync_dep_cache(p_ctx);
	const Vector<String> &all_files = dep_cache.get_sorted_files();

	Vector<String> targets;
	String single_raw = p_args.get("path", "");
	const bool is_single_target = !single_raw.is_empty();
	if (is_single_target) {
		String single = AssetService::canonicalize_res_path(single_raw, p_ctx);
		if (!FileAccess::exists(single)) {
			return AuthoringOpResult::failure("FILE_NOT_FOUND", single, vformat("File not found: '%s'.", single));
		}
		targets.push_back(single);
	} else {
		targets = all_files;
	}

	ResourceUID *ruid = ResourceUID::get_singleton();
	EditorFileSystem *efs = EditorFileSystem::get_singleton();

	Array fixed_files;
	Array unresolved;
	int total_fixed = 0;

	for (const String &file : targets) {
		if (!is_single_target) {
			const Vector<String> *cached_deps = dep_cache.forward_deps.getptr(file);
			if (!cached_deps || cached_deps->is_empty()) {
				continue;
			}
			bool has_potential_issue = false;
			for (const String &dep : *cached_deps) {
				if (!dep.begins_with("res://") || !FileAccess::exists(dep)) {
					has_potential_issue = true;
					break;
				}
			}
			if (!has_potential_issue) {
				continue;
			}
		}

		List<String> raw_deps;
		ResourceLoader::get_dependencies(file, &raw_deps, true);
		if (raw_deps.is_empty()) {
			continue;
		}

		HashMap<String, String> remaps;
		for (const String &raw : raw_deps) {
			Vector<String> parts = raw.split("::");
			String primary = parts.size() >= 1 ? parts[0] : raw;
			String fallback = parts.size() >= 3 ? parts[2] : String();

			String uid_resolved;
			if (primary.begins_with("uid://") && ruid) {
				ResourceUID::ID id = ruid->text_to_id(primary);
				if (id != ResourceUID::INVALID_ID && ruid->has_id(id)) {
					String candidate = ruid->get_id_path(id);
					if (!candidate.is_empty() && FileAccess::exists(candidate)) {
						uid_resolved = candidate;
					}
				}
			}

			// Case 1: UID resolves to an existing file, but embedded fallback path is stale/missing -> rewrite path!
			if (!uid_resolved.is_empty()) {
				if (!fallback.is_empty() && fallback != uid_resolved && !FileAccess::exists(fallback)) {
					remaps[fallback] = uid_resolved;
					remaps[uid_resolved] = uid_resolved;
				}
				continue;
			}

			// Case 2: Dependency path is broken/missing -> try basename + directory similarity lookup.
			String broken_path = !fallback.is_empty() ? fallback : primary;
			if (broken_path.is_empty() || broken_path.begins_with("uid://") || FileAccess::exists(broken_path)) {
				if (broken_path.begins_with("uid://")) {
					Dictionary u;
					u["file"] = file;
					u["missing_dep"] = broken_path;
					unresolved.push_back(u);
				}
				continue;
			}

			String best;
			String target_file = broken_path.get_file();
			if (const Vector<String> *bucket = dep_cache.basename_index.getptr(target_file)) {
				Vector<String> sorted_bucket = *bucket;
				sorted_bucket.sort();
				best = find_best_basename_match(broken_path, sorted_bucket);
			}
			if (!best.is_empty()) {
				remaps[broken_path] = best;
			} else {
				Dictionary u;
				u["file"] = file;
				u["missing_dep"] = broken_path;
				unresolved.push_back(u);
			}
		}

		if (!remaps.is_empty()) {
			if (!dry_run) {
				if (p_ctx.session && p_ctx.session->transaction().is_active()) {
					p_ctx.session->transaction().record_file_mutation(file);
					p_ctx.session->transaction().record_resource_cache_touch(file);
				}
				Error err = ResourceLoader::rename_dependencies(file, remaps);
				if (err != OK) {
					return AuthoringOpResult::failure("IO_ERROR", file, vformat("Failed to rewrite dependencies in '%s' (err=%d).", file, int(err)));
				}
				if (efs) {
					efs->update_file(file);
				}
				if (p_ctx.session) {
					p_ctx.session->invalidate_scene_cache(file);
				}
				notify_path_mutated(file);
			}

			Dictionary remap_json;
			for (const KeyValue<String, String> &kv : remaps) {
				if (kv.key != kv.value) {
					remap_json[kv.key] = kv.value;
					total_fixed++;
				}
			}
			if (!remap_json.is_empty()) {
				Dictionary entry;
				entry["path"] = file;
				entry["remaps"] = remap_json;
				fixed_files.push_back(entry);
			}
		}
	}

	Dictionary res;
	res["dry_run"] = dry_run;
	res["fixed_count"] = total_fixed;
	res["fixed_files"] = fixed_files;
	res["unresolved"] = unresolved;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult FileSystemService::_cmd_orphans(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AssetService::ensure_environment_ready(p_ctx, true);

	const String raw_dir = p_args.get("dir", "res://");
	const String dir = AssetService::canonicalize_res_path(raw_dir.is_empty() ? String("res://") : raw_dir, p_ctx);
	const bool exclude_roots = p_args.has("exclude_root_scenes") ? bool(p_args["exclude_root_scenes"]) : true;

	_sync_dep_cache(p_ctx);
	const Vector<String> &all_files = dep_cache.get_sorted_files();

	HashSet<String> referenced;
	if (exclude_roots) {
		collect_project_setting_referenced_paths(referenced);
	}

	String dir_prefix = dir == "res://" ? "res://" : (dir.ends_with("/") ? dir : (dir + "/"));
	Array orphans;
	for (const String &f : all_files) {
		if (!f.begins_with(dir_prefix)) {
			continue;
		}
		String fname = f.get_file();
		if (fname == "project.godot" || fname == "export_presets.cfg" || fname == "override.cfg" || fname == ".gdignore") {
			continue;
		}
		const bool has_file_owners = dep_cache.reverse_owners.has(f);
		if (!has_file_owners && !referenced.has(f)) {
			const Vector<String> *fdeps = dep_cache.forward_deps.getptr(f);
			Dictionary o;
			o["path"] = f;
			o["type"] = _get_cached_resource_type(f);
			o["deps_count"] = fdeps ? fdeps->size() : 0;
			orphans.push_back(o);
		}
	}

	Dictionary res;
	res["dir"] = dir;
	res["count"] = orphans.size();
	res["orphans"] = orphans;
	return AuthoringOpResult::success(res);
}

void register_filesystem_service() {
	AuthoringServiceRegistry::register_service(memnew(FileSystemService));
}
