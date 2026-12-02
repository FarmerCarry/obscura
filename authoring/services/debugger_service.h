/**************************************************************************/
/*  debugger_service.h                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"
#include "core/error/error_macros.h"
#include "core/io/logger.h"
#include "core/os/mutex.h"
#include "core/os/os.h"
#include "core/templates/hash_map.h"
#include "core/templates/vector.h"
#include "editor/debugger/editor_debugger_server.h"

class RemoteDebuggerPeer;

// Structured in-process and out-of-process debugger / profiler telemetry service (`debug.*`).
class DebuggerService : public AuthoringService {
public:
	struct CapturedStackFrame {
		String file;
		int line = 0;
		String function;
		Dictionary locals;
		Dictionary members;

		Dictionary to_dict() const;
	};

	struct CapturedDiagnostic {
		uint64_t seq = 0;
		uint64_t timestamp_msec = 0;
		String source; // "in_process" | "remote"
		String severity; // "error" | "warning"
		String type; // "script" | "shader" | "error" | "warning"
		String code; // "RUNTIME_SCRIPT_ERROR" | "SHADER_COMPILE_ERROR" | "ENGINE_ERROR" | "ENGINE_WARNING"
		String script;
		String file;
		int line = 0;
		String function;
		String target;
		String message;
		String rationale;
		Vector<CapturedStackFrame> stack_trace;

		Dictionary to_dict() const;
		AuthoringDiagnostic to_authoring_diagnostic(int p_op_index = -1) const;
	};

	struct CapturedLog {
		uint64_t seq = 0;
		uint64_t timestamp_msec = 0;
		String source; // "in_process" | "remote"
		String level; // "info" | "error" | "rich" | "editor"
		String text;

		Dictionary to_dict() const;
	};

private:
	class AuthoringLogInterceptor : public Logger {
		Mutex owner_mutex;
		DebuggerService *owner = nullptr;

	public:
		explicit AuthoringLogInterceptor(DebuggerService *p_owner) :
				owner(p_owner) {}

		void detach() {
			MutexLock lock(owner_mutex);
			owner = nullptr;
		}

		virtual void logv(const char *p_format, va_list p_list, bool p_err) override _PRINTF_FORMAT_ATTRIBUTE_2_0;
		virtual ~AuthoringLogInterceptor() override = default;
	};

	struct RemoteSession {
		int id = 0;
		Ref<RemoteDebuggerPeer> peer;
		int64_t remote_pid = 0;
		bool breaked = false;
		bool can_debug = false;
		String break_reason;
		Array last_stack_dump;
		Dictionary last_stack_vars;
		Array last_scene_tree;
		Array last_inspected_objects;
		Dictionary last_vmem;
		Vector<String> performance_names;
		Dictionary last_performance_monitors;
		HashMap<int, String> profiler_signatures;
		static constexpr int MAX_REMOTE_PROFILE_FRAMES = 64;
		Vector<Dictionary> last_profile_frames;
		int profile_frames_head = 0;
		int profile_frames_count = 0;
		Vector<Dictionary> last_visual_frames;
		int visual_frames_head = 0;
		int visual_frames_count = 0;
		Variant last_eval_result;
		bool has_eval_result = false;
	};

	static DebuggerService *singleton;

	mutable Mutex capture_mutex;
	ErrorHandlerList error_handler;
	bool error_handler_registered = false;
	AuthoringLogInterceptor *log_interceptor = nullptr;

	uint64_t next_diag_seq = 1;
	uint64_t next_log_seq = 1;
	Vector<CapturedDiagnostic> diagnostics_ring;
	int diag_head = 0;
	int diag_count = 0;
	Vector<CapturedLog> logs_ring;
	int log_head = 0;
	int log_count = 0;
	static constexpr int MAX_DIAGNOSTICS_RING = 512;
	static constexpr int MAX_LOGS_RING = 1024;

	// Out-of-process headless EditorDebuggerServer state.
	bool created_editor_settings = false;
	Ref<EditorDebuggerServer> debug_server;
	Vector<RemoteSession> remote_sessions;
	int next_session_id = 1;
	ProcessID child_pid = 0;
	bool has_child_pid = false;
	String child_project_path;
	String last_remote_uri;

	// Static ErrorHandler callback registered via add_error_handler().
	static void _on_error_handler(void *p_self, const char *p_func, const char *p_file, int p_line, const char *p_error, const char *p_rationale, bool p_editor_notify, ErrorHandlerType p_type);

	void _record_in_process_error(const char *p_func, const char *p_file, int p_line, const char *p_error, const char *p_rationale, ErrorHandlerType p_type);
	void _record_in_process_log(const String &p_text, bool p_err);
	void _push_diagnostic_locked(const CapturedDiagnostic &p_diag);
	void _push_log_locked(const CapturedLog &p_log);

	static Vector<CapturedStackFrame> _capture_live_script_stack(bool p_include_locals = true, bool p_include_members = false);
	static Variant _safe_variant_to_json(const Variant &p_val, int p_depth = 0);

	void _handle_remote_message(RemoteSession &p_session, const String &p_msg, uint64_t p_thread_id, const Array &p_data, Array &r_decoded_messages, Array &r_new_errors, Array &r_new_outputs);
	void _stop_server_internal(bool p_kill_child);

	// Command handlers.
	AuthoringOpResult _cmd_start_server(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_stop_server(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_run_project(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_poll(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_get_diagnostics(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_get_stack_trace(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_get_metrics(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_objectdb_snapshot(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_send_command(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_clear(const Dictionary &p_args, AuthoringContext &p_ctx);

public:
	DebuggerService();
	virtual ~DebuggerService() override;

	static DebuggerService *get_singleton() { return singleton; }

	// In-process diagnostic accessors used by SimCaptureService during sim.start / sim.step.
	void ensure_in_process_hooks();
	uint64_t get_current_diagnostic_seq() const;
	Vector<CapturedDiagnostic> get_diagnostics_since(uint64_t p_since_seq, bool p_include_warnings = true, const String &p_source_filter = String()) const;
	void clear_captured_data();

	virtual String get_domain() const override { return "debug"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
	virtual void shutdown() override;
};

void register_debugger_service();
