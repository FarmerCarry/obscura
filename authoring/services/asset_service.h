/**************************************************************************/
/*  asset_service.h                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"
#include "core/io/resource_importer.h"
#include "core/io/resource_uid.h"
#include "core/templates/vector.h"

class EditorFileSystem;
class EditorSceneFormatImporter;
class EditorScenePostImportPlugin;
class AuthoringTransaction;

class AssetService : public AuthoringService {
	static AssetService *instance;

	bool importers_initialized = false;
	bool created_editor_settings = false;
	String initialized_project_root;

	EditorFileSystem *owned_efs = nullptr;
	Vector<Ref<ResourceImporter>> registered_importers;
	Vector<Ref<EditorSceneFormatImporter>> registered_scene_importers;
	Vector<Ref<EditorScenePostImportPlugin>> registered_post_importers;

	void _ensure_project_data_dirs(const String &p_project_root);
	void _register_builtin_importers();
	void _ensure_ready_internal(const AuthoringContext &p_ctx, bool p_deterministic_uid);

	AuthoringOpResult _cmd_scan(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_import(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_reimport(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_get_import_options(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_set_import_options(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_list(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_uid_resolve(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_deps(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_slice_sprite_sheet(const Dictionary &p_args, AuthoringContext &p_ctx);

	Error _import_single_file(const String &p_res_path, const String &p_custom_importer, const Dictionary &p_options, bool p_deterministic_uid, bool p_regenerate_uid, AuthoringContext &p_ctx, Dictionary &r_info, String &r_error_msg, bool p_save_uid_cache = true, bool p_ensure_ready = true, uint64_t *r_uid_save_usec = nullptr);

public:
	AssetService();
	virtual ~AssetService() override;

	virtual String get_domain() const override { return "asset"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;

	static AssetService *get_singleton() { return instance; }

	// Shared headless helpers used by both AssetService and FileSystemService.
	static void ensure_environment_ready(const AuthoringContext &p_ctx, bool p_deterministic_uid = true);
	static ResourceUID::ID compute_deterministic_uid(const String &p_res_path);
	static String canonicalize_res_path(const String &p_path, const AuthoringContext &p_ctx);
	static void record_dir_chain_creation(AuthoringTransaction &p_txn, const String &p_dir_path);
	static Array collect_dependencies_array(const String &p_res_path, bool p_recursive = false, int *r_broken_count = nullptr);
};

void register_asset_service();
