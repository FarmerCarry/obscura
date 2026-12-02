/**************************************************************************/
/*  sim_capture_service.h                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"
#include "core/object/ref_counted.h"
#include "core/templates/vector.h"
#include "scene/resources/environment.h"
#include "scene/resources/material.h"
#include "scene/resources/shader.h"

class Node;
class SubViewport;
class Camera3D;

// Offscreen GPU multi-buffer capture (`rgb`, `depth`, `normal`, `node_id_mask`)
// and unlocked deterministic fast-step simulation service (`sim.*`).
class SimCaptureService : public AuthoringService {
private:
	SubViewport *sim_viewport = nullptr;
	ObjectID sim_viewport_id;
	Node *sim_root = nullptr;
	ObjectID sim_root_id;
	String current_scene_path;
	Size2i viewport_size = Size2i(640, 360);
	bool transparent_bg = false;
	int64_t total_ticks = 0;
	double sim_time = 0.0;
	bool has_captured_once = false;

	// Cached auxiliary pass shaders/materials (released cleanly in shutdown()).
	Ref<Shader> depth_shader;
	Ref<ShaderMaterial> depth_material;
	Ref<Shader> normal_shader;
	Ref<ShaderMaterial> normal_material;
	Ref<Shader> node_id_3d_shader;
	Ref<Shader> node_id_2d_shader;

	bool _has_live_sim() const;
	void _ensure_shaders();
	void _release_shaders();
	void _stop_sim();

	Node *_resolve_sim_node(const String &p_node_path) const;
	void _inject_input_event(const Dictionary &p_input);
	void _sync_physics_transforms();
	void _render_viewport_frames(int p_frames, double p_step);

	// Capture helpers.
	Ref<Image> _readback_viewport_image();
	bool _capture_rgb(const String &p_out_path, double p_step, Dictionary &r_info, String &r_err);
	bool _capture_depth(const String &p_out_path, const Dictionary &p_args, Dictionary &r_info, String &r_err);
	bool _capture_normal(const String &p_out_path, Dictionary &r_info, String &r_err);
	bool _capture_node_id_mask(const String &p_out_path, Dictionary &r_info, Dictionary &r_legend, String &r_err);

	static Dictionary _node_to_tree_dict(Node *p_node, Node *p_root, int p_depth, int p_max_depth, const Vector<String> &p_props);
	static Dictionary _node_to_detail_dict(Node *p_node, Node *p_root, const Vector<String> &p_props);

	// Command handlers.
	AuthoringOpResult _cmd_start(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_step(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_step_and_capture(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_stop(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_query_tree(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_query_node(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_query_physics(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_eval(const Dictionary &p_args, AuthoringContext &p_ctx);

public:
	SimCaptureService() = default;
	virtual ~SimCaptureService() override;

	virtual String get_domain() const override { return "sim"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;
};

void register_sim_capture_service();
