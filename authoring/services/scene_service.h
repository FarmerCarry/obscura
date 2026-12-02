/**************************************************************************/
/*  scene_service.h                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"

class Node;

class SceneService : public AuthoringService {
	Node *resolve_node(Node *p_root, const String &p_node_path) const;
	void set_owner_recursive(Node *p_node, Node *p_new_owner, Node *p_old_owner) const;
	Dictionary serialize_node_tree(Node *p_node, Node *p_root, bool p_include_properties, int p_depth, int p_max_depth) const;
	Error save_scene_node(Node *p_root, const String &p_res_path, AuthoringContext &p_ctx, String &r_err) const;

	AuthoringOpResult cmd_scene_create(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_scene_open(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_scene_inspect(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_scene_patch(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_scene_save(const Dictionary &p_args, AuthoringContext &p_ctx);

	AuthoringOpResult cmd_resource_create(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_resource_patch(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_resource_inspect(const Dictionary &p_args, AuthoringContext &p_ctx);

	AuthoringOpResult cmd_script_create(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_script_patch(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult cmd_script_validate(const Dictionary &p_args, AuthoringContext &p_ctx);

	AuthoringOpResult validate_gdscript(const String &p_path, const String &p_source) const;
	AuthoringOpResult validate_shader(const String &p_path, const String &p_source) const;

public:
	virtual String get_domain() const override { return "scene"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
};

void register_scene_service();
