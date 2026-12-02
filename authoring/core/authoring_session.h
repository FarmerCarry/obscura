/**************************************************************************/
/*  authoring_session.h                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/vector.h"
#include "core/variant/dictionary.h"
#include "core/variant/variant.h"

class Node;

// Transactional journal supporting atomic multi-op batch rollback across:
// - res:// and project files (byte-exact snapshots before mutation/deletion, removal of newly created files)
// - .import sidecars and .godot/imported/* artifacts
// - .godot/uid_cache.bin and in-memory ResourceUID mappings
// - project.godot and in-memory ProjectSettings state
// - in-memory ResourceCache entries and open AuthoringSession scenes
class AuthoringTransaction {
public:
	struct FileSnapshot {
		String abs_path;
		bool existed = false;
		Vector<uint8_t> original_bytes;
		String disk_backup_path;
	};

	struct ProjectSettingUndoEntry {
		bool existed_before = false;
		Variant old_value;
	};

	static constexpr uint64_t INLINE_SNAPSHOT_MAX_BYTES = 262144; // 256 KiB
	static constexpr uint64_t STREAM_COPY_CHUNK_BYTES = 65536; // 64 KiB

private:
	bool active = false;
	String project_root;
	String active_undo_dir;
	uint64_t next_disk_snapshot_id = 0;

	// Ordered list of snapshotted paths so rollback runs in reverse chronological order.
	Vector<String> snapshotted_order;
	HashMap<String, FileSnapshot> file_snapshots;

	// Directories newly created during this transaction (removed in reverse order if empty on rollback).
	Vector<String> created_dirs;
	HashSet<String> created_dirs_set;

	// Resource paths touched during this transaction (evicted/reloaded from disk on rollback).
	HashSet<String> touched_resources;

	// ProjectSettings snapshot (copy-on-write per-key deltas + full snapshot fallback).
	bool project_file_snapshotted = false;
	bool project_settings_snapshotted = false;
	HashMap<String, Variant> project_settings_values;
	HashMap<String, ProjectSettingUndoEntry> project_setting_deltas;

	// ResourceUID cache snapshot.
	bool uid_cache_snapshotted = false;
	HashMap<int64_t, String> uid_cache_entries;

	String normalize_abs_path(const String &p_path) const;
	String get_undo_staging_dir() const;
	void snapshot_project_file_once();

public:
	void set_project_root(const String &p_project_root) { project_root = p_project_root; }
	const String &get_project_root() const { return project_root; }

	bool is_active() const { return active; }

	void begin();
	void commit();
	void rollback();

	// Call BEFORE mutating or deleting a file (accepts res://, relative, or absolute path).
	// If the file exists, captures its exact original bytes; if it does not exist yet,
	// marks it for deletion on rollback. Idempotent per path within a transaction.
	void record_file_mutation(const String &p_path);

	// Call BEFORE creating a new file (accepts res://, relative, or absolute path).
	// If the file does not exist yet, marks it for removal on rollback; if it already
	// exists, automatically captures its original bytes like record_file_mutation().
	void record_file_creation(const String &p_path);

	// Alias for record_file_mutation() when deleting a file.
	void record_file_deletion(const String &p_path) { record_file_mutation(p_path); }

	// Record a newly created directory (removed on rollback if empty).
	void record_dir_creation(const String &p_path);

	// Copy-on-write ProjectSettings undo: snapshots project.godot once and records
	// only p_key's pre-mutation state on first write (avoids full get_property_list()).
	void record_project_setting_key(const String &p_key);

	// Snapshot project.godot and live in-memory ProjectSettings (full fallback).
	void snapshot_project_settings();

	// Remove any disk-backed large-file undo staging files and .godot/.txn_undo dir.
	void cleanup_disk_snapshots(bool p_check_default_dir = false);

	// Snapshot .godot/uid_cache.bin and live in-memory ResourceUID mappings.
	void snapshot_uid_cache();

	// Mark a res:// resource path as modified so rollback reloads/clears cached Resource instances.
	void record_resource_cache_touch(const String &p_res_path);
};

class AuthoringSession {
public:
	struct OpenSceneEntry {
		String res_path;
		Node *root = nullptr;
		bool dirty = false;
	};

private:
	String project_root;
	AuthoringTransaction txn;
	HashMap<String, OpenSceneEntry> open_scenes;

public:
	AuthoringSession();
	~AuthoringSession();

	void set_project_root(const String &p_root);
	String get_project_root() const;

	// Path resolution helpers (res:// <-> absolute filesystem path).
	String resolve_path(const String &p_path) const;
	String to_res_path(const String &p_path) const;

	// Transactional journal access.
	AuthoringTransaction &transaction() { return txn; }
	const AuthoringTransaction &transaction() const { return txn; }

	// Open/cached scene management (owned by session; freed cleanly on close/reset/destruction).
	Node *get_open_scene(const String &p_res_path) const;
	bool has_open_scene(const String &p_res_path) const;
	bool is_scene_dirty(const String &p_res_path) const;
	void set_open_scene(const String &p_res_path, Node *p_root, bool p_dirty = false);
	void mark_scene_dirty(const String &p_res_path, bool p_dirty = true);
	void close_scene(const String &p_res_path);
	void invalidate_scene_cache(const String &p_res_path);
	void close_all_scenes();
	Vector<String> get_open_scene_paths() const;

	// Releases all open scenes and resets transaction state cleanly.
	void reset();
};
