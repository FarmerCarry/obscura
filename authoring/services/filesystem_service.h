/**************************************************************************/
/*  filesystem_service.h                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"

#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"

class FileSystemService : public AuthoringService {
	struct DependencyGraphCache {
		bool initialized = false;
		bool all_dirty = false;
		String cached_root;
		HashMap<String, uint64_t> file_mtime;
		HashMap<String, Vector<String>> forward_deps; // owner -> [dep...]
		HashMap<String, HashSet<String>> reverse_owners; // dep -> {owner...}
		HashMap<String, Vector<String>> basename_index; // filename -> [res://...]
		HashMap<String, String> file_resource_type; // file -> ResourceLoader::get_resource_type
		HashSet<String> dirty_paths;
		Vector<String> sorted_files_cache;
		bool sorted_files_dirty = true;

		void clear() {
			initialized = false;
			all_dirty = false;
			cached_root = String();
			file_mtime.clear();
			forward_deps.clear();
			reverse_owners.clear();
			basename_index.clear();
			file_resource_type.clear();
			dirty_paths.clear();
			sorted_files_cache.clear();
			sorted_files_dirty = true;
		}

		const Vector<String> &get_sorted_files() {
			if (sorted_files_dirty) {
				sorted_files_cache.clear();
				sorted_files_cache.reserve(file_mtime.size());
				for (const KeyValue<String, uint64_t> &E : file_mtime) {
					sorted_files_cache.push_back(E.key);
				}
				sorted_files_cache.sort();
				sorted_files_dirty = false;
			}
			return sorted_files_cache;
		}
	};

	static FileSystemService *singleton;
	DependencyGraphCache dep_cache;

	String _canonicalize_cache_res_path(const String &p_path) const;
	void _remove_file_from_cache(const String &p_res_path);
	void _update_file_in_cache(const String &p_res_path, uint64_t p_mtime);
	void _sync_dep_cache(const AuthoringContext &p_ctx);
	String _get_cached_resource_type(const String &p_res_path);

	AuthoringOpResult _do_move(const String &p_from_raw, const String &p_to_raw, bool p_overwrite, AuthoringContext &p_ctx);

	AuthoringOpResult _cmd_move(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_rename(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_remove(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_duplicate(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_deps(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_owners(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_fix_deps(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_orphans(const Dictionary &p_args, AuthoringContext &p_ctx);

public:
	FileSystemService();
	virtual ~FileSystemService() override;

	virtual String get_domain() const override { return "fs"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;

	// Lightweight hooks invoked on file mutations / rollbacks to incrementally invalidate the reverse-dependency graph.
	static void notify_path_mutated(const String &p_path);
	static void notify_all_dirty();
};

void register_filesystem_service();
