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
	static SimCaptureService *singleton;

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

	// Simulation & capture timing telemetry snapshot fields.
	int64_t last_step_ticks = 0;
	uint64_t last_step_physics_usec = 0;
	double last_usec_per_tick = 0.0;
	uint64_t last_capture_total_usec = 0;
	Dictionary last_pass_usec;

	// Bounded circular Chrome Trace / Perfetto span ring (2,048 entries).
	struct TraceSpan {
		String name;
		String cat;
		uint64_t ts_usec = 0;
		uint64_t dur_usec = 0;
		int64_t pid = 0;
		int64_t tid = 0;
		Dictionary args;
	};
	static constexpr int MAX_TRACE_EVENTS = 2048;
	Vector<TraceSpan> trace_events;
	int trace_head = 0;
	int trace_count = 0;

	// Cached auxiliary pass shaders/materials/environment (released cleanly in shutdown()).
	Ref<Environment> cached_flat_env;
	Vector<Ref<ShaderMaterial>> node_id_3d_pool;
	Vector<Ref<ShaderMaterial>> node_id_2d_pool;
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
	void _destroy_viewport();
	void _record_trace_span(const String &p_name, const String &p_cat, uint64_t p_ts_usec, uint64_t p_dur_usec, const Dictionary &p_args = Dictionary(), int64_t p_tid = 0);

	Node *_resolve_sim_node(const String &p_node_path) const;
	void _inject_input_event(const Dictionary &p_input);
	void _sync_physics_transforms();
	void _render_viewport_frames(int p_frames, double p_step);

	// Capture helpers.
	Ref<Image> _readback_viewport_image();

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
	SimCaptureService();
	virtual ~SimCaptureService() override;

	static SimCaptureService *get_singleton() { return singleton; }
	static Dictionary get_telemetry_snapshot();
	static Array get_trace_events(bool p_clear = false);

	virtual String get_domain() const override { return "sim"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;
};

void register_sim_capture_service();
