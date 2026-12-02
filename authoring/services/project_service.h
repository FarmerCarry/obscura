/**************************************************************************/
/*  project_service.h                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"

class EditorExport;
class EditorFileSystem;

class ProjectService : public AuthoringService {
	bool owned_editor_paths = false;
	bool owned_editor_settings = false;
	EditorFileSystem *owned_efs = nullptr;
	ObjectID owned_efs_id;
	EditorExport *owned_export = nullptr;
	ObjectID owned_export_id;
	bool exporters_registered = false;

	bool ensure_export_environment(AuthoringContext &p_ctx, String &r_err);
	void sync_filesystem_for_export();
	String discover_template(const String &p_filename, const AuthoringContext &p_ctx) const;
	void save_export_presets_sync(AuthoringContext &p_ctx);

	AuthoringOpResult cmd_init(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_get_settings(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_set_settings(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_set_input_map(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_add_autoload(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_export_preset_upsert(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_export_common(const String &p_mode, const Dictionary &p_args, AuthoringContext &p_ctx);

public:
	virtual String get_domain() const override { return "project"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;
};

void register_project_service();
