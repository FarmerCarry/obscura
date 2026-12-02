/**************************************************************************/
/*  authoring_session.cpp                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring_session.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource.h"
#include "core/io/resource_uid.h"
#include "core/os/memory.h"
#include "scene/main/node.h"

String AuthoringTransaction::normalize_abs_path(const String &p_path) const {
	if (p_path.is_empty()) {
		return String();
	}
	String path = p_path.replace_char('\\', '/');
	if (path.begins_with("res://")) {
		if (!project_root.is_empty()) {
			String rel = path.trim_prefix("res://");
			return project_root.path_join(rel).simplify_path();
		}
		if (ProjectSettings::get_singleton()) {
			return ProjectSettings::get_singleton()->globalize_path(path).simplify_path();
		}
		return path;
	}
	if (path.is_relative_path() && !project_root.is_empty()) {
		return project_root.path_join(path).simplify_path();
	}
	return path.simplify_path();
}

void AuthoringTransaction::begin() {
	active = true;
	snapshotted_order.clear();
	file_snapshots.clear();
	created_dirs.clear();
	created_dirs_set.clear();
	touched_resources.clear();
	project_settings_snapshotted = false;
	project_settings_values.clear();
	uid_cache_snapshotted = false;
	uid_cache_entries.clear();
}

void AuthoringTransaction::commit() {
	active = false;
	snapshotted_order.clear();
	file_snapshots.clear();
	created_dirs.clear();
	created_dirs_set.clear();
	touched_resources.clear();
	project_settings_snapshotted = false;
	project_settings_values.clear();
	uid_cache_snapshotted = false;
	uid_cache_entries.clear();
}

void AuthoringTransaction::record_file_mutation(const String &p_path) {
	if (!active || p_path.is_empty()) {
		return;
	}
	String abs = normalize_abs_path(p_path);
	if (abs.is_empty() || file_snapshots.has(abs)) {
		return;
	}

	FileSnapshot snap;
	snap.abs_path = abs;
	if (FileAccess::exists(abs)) {
		snap.existed = true;
		Error err = OK;
		Ref<FileAccess> f = FileAccess::open(abs, FileAccess::READ, &err);
		if (err == OK && f.is_valid()) {
			uint64_t len = f->get_length();
			snap.original_bytes.resize(len);
			if (len > 0) {
				f->get_buffer(snap.original_bytes.ptrw(), len);
			}
		}
	} else {
		snap.existed = false;
	}

	file_snapshots[abs] = snap;
	snapshotted_order.push_back(abs);

	if (p_path.begins_with("res://")) {
		touched_resources.insert(p_path);
	}
}

void AuthoringTransaction::record_file_creation(const String &p_path) {
	record_file_mutation(p_path);
}

void AuthoringTransaction::record_dir_creation(const String &p_path) {
	if (!active || p_path.is_empty()) {
		return;
	}
	String abs = normalize_abs_path(p_path);
	if (abs.is_empty() || created_dirs_set.has(abs)) {
		return;
	}
	if (!DirAccess::dir_exists_absolute(abs)) {
		created_dirs_set.insert(abs);
		created_dirs.push_back(abs);
	}
}

void AuthoringTransaction::snapshot_project_settings() {
	if (!active || project_settings_snapshotted) {
		return;
	}
	project_settings_snapshotted = true;

	// Snapshot project.godot file on disk.
	if (!project_root.is_empty()) {
		record_file_mutation(project_root.path_join("project.godot"));
	} else if (ProjectSettings::get_singleton()) {
		record_file_mutation("res://project.godot");
	}

	// Snapshot in-memory ProjectSettings values.
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (ps) {
		List<PropertyInfo> props;
		ps->get_property_list(&props);
		for (const PropertyInfo &pi : props) {
			if (pi.usage & PROPERTY_USAGE_STORAGE) {
				project_settings_values[pi.name] = ps->get_setting(pi.name);
			}
		}
	}
}

void AuthoringTransaction::snapshot_uid_cache() {
	if (!active || uid_cache_snapshotted) {
		return;
	}
	uid_cache_snapshotted = true;

	String cache_file = ResourceUID::get_cache_file();
	if (!cache_file.is_empty()) {
		record_file_mutation(cache_file);
	}
}

void AuthoringTransaction::record_resource_cache_touch(const String &p_res_path) {
	if (!active || p_res_path.is_empty()) {
		return;
	}
	touched_resources.insert(p_res_path);
}

void AuthoringTransaction::rollback() {
	if (!active) {
		return;
	}

	// 1. Restore snapshotted files in reverse order.
	for (int i = snapshotted_order.size() - 1; i >= 0; i--) {
		const String &abs = snapshotted_order[i];
		const FileSnapshot *snap = file_snapshots.getptr(abs);
		if (!snap) {
			continue;
		}
		if (snap->existed) {
			String parent_dir = abs.get_base_dir();
			if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
				DirAccess::make_dir_recursive_absolute(parent_dir);
			}
			Error err = OK;
			Ref<FileAccess> f = FileAccess::open(abs, FileAccess::WRITE, &err);
			if (err == OK && f.is_valid()) {
				if (!snap->original_bytes.is_empty()) {
					f->store_buffer(snap->original_bytes.ptr(), snap->original_bytes.size());
				}
				f->close();
			}
		} else {
			if (FileAccess::exists(abs)) {
				DirAccess::remove_absolute(abs);
			}
		}
	}

	// 2. Remove newly created directories in reverse order (only if empty).
	for (int i = created_dirs.size() - 1; i >= 0; i--) {
		const String &abs_dir = created_dirs[i];
		if (DirAccess::dir_exists_absolute(abs_dir)) {
			DirAccess::remove_absolute(abs_dir);
		}
	}

	// 3. Restore in-memory ProjectSettings if snapshotted.
	if (project_settings_snapshotted && ProjectSettings::get_singleton()) {
		ProjectSettings *ps = ProjectSettings::get_singleton();
		List<PropertyInfo> current_props;
		ps->get_property_list(&current_props);
		for (const PropertyInfo &pi : current_props) {
			if ((pi.usage & PROPERTY_USAGE_STORAGE) && !project_settings_values.has(pi.name)) {
				ps->clear(pi.name);
			}
		}
		for (const KeyValue<String, Variant> &E : project_settings_values) {
			ps->set_setting(E.key, E.value);
		}
	}

	// 4. Reload ResourceUID cache from restored .godot/uid_cache.bin.
	if (uid_cache_snapshotted && ResourceUID::get_singleton()) {
		String cache_file = ResourceUID::get_cache_file();
		if (FileAccess::exists(cache_file)) {
			ResourceUID::get_singleton()->load_from_cache(true);
		} else {
			ResourceUID::get_singleton()->clear();
		}
	}

	// 5. Clear stale cached Resource entries for touched res:// paths.
	for (const String &res_path : touched_resources) {
		Ref<Resource> cached = ResourceCache::get_ref(res_path);
		if (cached.is_valid()) {
			cached->set_path(String());
		}
	}

	commit();
}

AuthoringSession::AuthoringSession() {
	if (ProjectSettings::get_singleton()) {
		String res_path = ProjectSettings::get_singleton()->get_resource_path();
		if (!res_path.is_empty()) {
			set_project_root(res_path);
		}
	}
}

AuthoringSession::~AuthoringSession() {
	reset();
}

void AuthoringSession::set_project_root(const String &p_root) {
	project_root = p_root.replace_char('\\', '/').simplify_path();
	txn.set_project_root(project_root);
}

String AuthoringSession::get_project_root() const {
	if (!project_root.is_empty()) {
		return project_root;
	}
	if (ProjectSettings::get_singleton()) {
		return ProjectSettings::get_singleton()->get_resource_path().replace_char('\\', '/').simplify_path();
	}
	return String();
}

String AuthoringSession::resolve_path(const String &p_path) const {
	if (p_path.is_empty()) {
		return String();
	}
	String clean = p_path.replace_char('\\', '/');
	String root = get_project_root();
	if (clean.begins_with("res://")) {
		String rel = clean.trim_prefix("res://");
		if (!root.is_empty()) {
			return root.path_join(rel).simplify_path();
		}
		if (ProjectSettings::get_singleton()) {
			return ProjectSettings::get_singleton()->globalize_path(clean).simplify_path();
		}
		return clean;
	}
	if (clean.is_relative_path() && !root.is_empty()) {
		return root.path_join(clean).simplify_path();
	}
	return clean.simplify_path();
}

String AuthoringSession::to_res_path(const String &p_path) const {
	if (p_path.is_empty()) {
		return String();
	}
	String clean = p_path.replace_char('\\', '/');
	if (clean.begins_with("res://")) {
		String rel = clean.trim_prefix("res://").simplify_path();
		while (rel.begins_with("/")) {
			rel = rel.substr(1);
		}
		return "res://" + rel;
	}
	String root = get_project_root();
	if (!root.is_empty()) {
		String abs = clean.simplify_path();
		String root_slash = root.ends_with("/") ? root : (root + "/");
		if (abs.to_lower().begins_with(root_slash.to_lower())) {
			return "res://" + abs.substr(root_slash.length());
		}
	}
	if (ProjectSettings::get_singleton()) {
		String localized = ProjectSettings::get_singleton()->localize_path(clean);
		if (localized.begins_with("res://")) {
			return localized;
		}
	}
	if (clean.is_relative_path()) {
		return "res://" + clean.simplify_path();
	}
	return clean;
}

Node *AuthoringSession::get_open_scene(const String &p_res_path) const {
	String key = to_res_path(p_res_path);
	const OpenSceneEntry *entry = open_scenes.getptr(key);
	return entry ? entry->root : nullptr;
}

bool AuthoringSession::has_open_scene(const String &p_res_path) const {
	return open_scenes.has(to_res_path(p_res_path));
}

bool AuthoringSession::is_scene_dirty(const String &p_res_path) const {
	String key = to_res_path(p_res_path);
	const OpenSceneEntry *entry = open_scenes.getptr(key);
	return entry ? entry->dirty : false;
}

void AuthoringSession::set_open_scene(const String &p_res_path, Node *p_root, bool p_dirty) {
	String key = to_res_path(p_res_path);
	if (open_scenes.has(key)) {
		OpenSceneEntry &existing = open_scenes[key];
		if (existing.root && existing.root != p_root) {
			memdelete(existing.root);
		}
		existing.root = p_root;
		existing.dirty = p_dirty;
	} else {
		OpenSceneEntry entry;
		entry.res_path = key;
		entry.root = p_root;
		entry.dirty = p_dirty;
		open_scenes[key] = entry;
	}
}

void AuthoringSession::mark_scene_dirty(const String &p_res_path, bool p_dirty) {
	String key = to_res_path(p_res_path);
	OpenSceneEntry *entry = open_scenes.getptr(key);
	if (entry) {
		entry->dirty = p_dirty;
	}
}

void AuthoringSession::close_scene(const String &p_res_path) {
	String key = to_res_path(p_res_path);
	OpenSceneEntry *entry = open_scenes.getptr(key);
	if (entry) {
		if (entry->root) {
			memdelete(entry->root);
		}
		open_scenes.erase(key);
	}
}

void AuthoringSession::invalidate_scene_cache(const String &p_res_path) {
	close_scene(p_res_path);
}

void AuthoringSession::close_all_scenes() {
	for (KeyValue<String, OpenSceneEntry> &E : open_scenes) {
		if (E.value.root) {
			memdelete(E.value.root);
			E.value.root = nullptr;
		}
	}
	open_scenes.clear();
}

Vector<String> AuthoringSession::get_open_scene_paths() const {
	Vector<String> paths;
	for (const KeyValue<String, OpenSceneEntry> &E : open_scenes) {
		paths.push_back(E.key);
	}
	return paths;
}

void AuthoringSession::reset() {
	if (txn.is_active()) {
		txn.rollback();
	}
	close_all_scenes();
}
