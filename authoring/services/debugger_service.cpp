/**************************************************************************/
/*  debugger_service.cpp                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring/services/debugger_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/daemon/authoring_daemon.h"
#include "authoring/protocol/protocol_schema.h"
#include "authoring/services/sim_capture_service.h"
#include "core/config/project_settings.h"
#include "core/debugger/debugger_marshalls.h"
#include "core/debugger/remote_debugger.h"
#include "core/debugger/remote_debugger_peer.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/io/resource.h"
#include "core/object/class_db.h"
#include "core/object/object.h"
#include "core/object/script_backtrace.h"
#include "core/object/script_language.h"
#include "core/os/os.h"
#include "core/os/time.h"
#include "editor/file_system/editor_paths.h"
#include "editor/settings/editor_settings.h"
#include "main/performance.h"
#include "scene/debugger/scene_debugger_object.h"
#include "scene/main/node.h"
#include "servers/debugger/servers_debugger.h"
#include "servers/rendering/rendering_server.h"

#include <cstdio>
#include <cstring>

#ifdef WINDOWS_ENABLED
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#ifdef ERROR
#undef ERROR
#endif
#ifdef DELETE
#undef DELETE
#endif
#ifdef INTERFACE
#undef INTERFACE
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#else
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace {

static void _query_process_rss_bytes(int64_t &r_rss_bytes, int64_t &r_peak_rss_bytes) {
	r_rss_bytes = 0;
	r_peak_rss_bytes = 0;
#ifdef WINDOWS_ENABLED
	PROCESS_MEMORY_COUNTERS pmc;
	std::memset(&pmc, 0, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	if (::GetProcessMemoryInfo(::GetCurrentProcess(), &pmc, sizeof(pmc))) {
		r_rss_bytes = static_cast<int64_t>(pmc.WorkingSetSize);
		r_peak_rss_bytes = static_cast<int64_t>(pmc.PeakWorkingSetSize);
	}
#else
	if (FILE *f = std::fopen("/proc/self/statm", "r")) {
		unsigned long long size_pages = 0;
		unsigned long long rss_pages = 0;
		if (std::fscanf(f, "%llu %llu", &size_pages, &rss_pages) == 2) {
			long page_size = ::sysconf(_SC_PAGESIZE);
			if (page_size > 0) {
				r_rss_bytes = static_cast<int64_t>(rss_pages) * static_cast<int64_t>(page_size);
			}
		}
		std::fclose(f);
	}
	struct rusage ru;
	std::memset(&ru, 0, sizeof(ru));
	if (::getrusage(RUSAGE_SELF, &ru) == 0) {
#ifdef __APPLE__
		r_peak_rss_bytes = static_cast<int64_t>(ru.ru_maxrss);
#else
		r_peak_rss_bytes = static_cast<int64_t>(ru.ru_maxrss) * 1024;
#endif
		if (r_rss_bytes <= 0) {
			r_rss_bytes = r_peak_rss_bytes;
		}
	}
#endif
}

} // namespace

DebuggerService *DebuggerService::singleton = nullptr;

// ---------------------------------------------------------------------------
// Captured struct serializers
// ---------------------------------------------------------------------------

Dictionary DebuggerService::CapturedStackFrame::to_dict() const {
	Dictionary d;
	d["file"] = file;
	d["line"] = line;
	d["function"] = function;
	d["locals"] = locals;
	if (!members.is_empty()) {
		d["members"] = members;
	}
	return d;
}

Dictionary DebuggerService::CapturedDiagnostic::to_dict() const {
	Dictionary d;
	d["seq"] = (int64_t)seq;
	d["timestamp_msec"] = (int64_t)timestamp_msec;
	d["source"] = source;
	d["severity"] = severity;
	d["type"] = type;
	d["code"] = code;
	d["script"] = script;
	d["file"] = file;
	d["line"] = line;
	d["function"] = function;
	d["target"] = target;
	d["message"] = message;
	if (!rationale.is_empty()) {
		d["rationale"] = rationale;
	}
	Array st;
	for (int i = 0; i < stack_trace.size(); i++) {
		st.push_back(stack_trace[i].to_dict());
	}
	d["stack_trace"] = st;
	return d;
}

AuthoringDiagnostic DebuggerService::CapturedDiagnostic::to_authoring_diagnostic(int p_op_index) const {
	AuthoringDiagnostic diag;
	diag.op_index = p_op_index;
	diag.code = code;
	diag.target = target;
	diag.message = message;
	return diag;
}

Dictionary DebuggerService::CapturedLog::to_dict() const {
	Dictionary d;
	d["seq"] = (int64_t)seq;
	d["timestamp_msec"] = (int64_t)timestamp_msec;
	d["source"] = source;
	d["level"] = level;
	d["text"] = text;
	return d;
}

// ---------------------------------------------------------------------------
// Log interceptor
// ---------------------------------------------------------------------------

void DebuggerService::AuthoringLogInterceptor::logv(const char *p_format, va_list p_list, bool p_err) {
	static thread_local bool in_log_interceptor = false;
	if (in_log_interceptor) {
		return;
	}
	in_log_interceptor = true;

	DebuggerService *target_owner = nullptr;
	{
		MutexLock lock(owner_mutex);
		target_owner = owner;
	}

	if (target_owner && p_format) {
		va_list copy;
		va_copy(copy, p_list);
		int len = vsnprintf(nullptr, 0, p_format, copy);
		va_end(copy);

		if (len > 0) {
			Vector<char> buf;
			buf.resize(len + 1);
			vsnprintf(buf.ptrw(), buf.size(), p_format, p_list);
			String msg = String::utf8(buf.ptr(), len).strip_edges(false, true);
			if (!msg.is_empty()) {
				target_owner->_record_in_process_log(msg, p_err);
			}
		}
	}

	in_log_interceptor = false;
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

DebuggerService::DebuggerService() {
	singleton = this;
	ensure_in_process_hooks();
}

DebuggerService::~DebuggerService() {
	shutdown();
	if (singleton == this) {
		singleton = nullptr;
	}
}

void DebuggerService::ensure_in_process_hooks() {
	if (!error_handler_registered) {
		error_handler.errfunc = &DebuggerService::_on_error_handler;
		error_handler.userdata = this;
		error_handler.next = nullptr;
		add_error_handler(&error_handler);
		error_handler_registered = true;
	}
	if (!log_interceptor && OS::get_singleton()) {
		log_interceptor = memnew(AuthoringLogInterceptor(this));
		OS::get_singleton()->add_logger(log_interceptor);
	}
}

void DebuggerService::shutdown() {
	if (error_handler_registered) {
		remove_error_handler(&error_handler);
		error_handler_registered = false;
	}
	if (log_interceptor) {
		// Owned by OS::CompositeLogger; detach so OS::~OS() frees it safely with zero dangling refs.
		log_interceptor->detach();
		log_interceptor = nullptr;
	}
	_stop_server_internal(true);
	if (created_editor_settings) {
		EditorSettings::destroy();
		created_editor_settings = false;
	}
}

// ---------------------------------------------------------------------------
// Safe Variant -> JSON conversion (for debugger locals/members/inspect)
// ---------------------------------------------------------------------------

Variant DebuggerService::_safe_variant_to_json(const Variant &p_val, int p_depth) {
	if (p_depth > 4) {
		return p_val.stringify();
	}
	switch (p_val.get_type()) {
		case Variant::NIL:
		case Variant::BOOL:
		case Variant::INT:
		case Variant::FLOAT:
		case Variant::STRING:
			return p_val;
		case Variant::STRING_NAME:
		case Variant::NODE_PATH:
			return String(p_val);
		case Variant::OBJECT: {
			Object *obj = p_val.get_validated_object();
			if (!obj) {
				return Variant();
			}
			Dictionary d;
			d["class"] = obj->get_class();
			d["object_id"] = (int64_t)obj->get_instance_id();
			if (const Node *node = Object::cast_to<Node>(obj)) {
				d["name"] = String(node->get_name());
				if (node->is_inside_tree()) {
					d["path"] = String(node->get_path());
				}
			} else if (const Resource *res = Object::cast_to<Resource>(obj)) {
				if (!res->get_path().is_empty()) {
					d["path"] = res->get_path();
				}
			}
			return d;
		}
		case Variant::ARRAY: {
			Array src = p_val;
			Array dst;
			int lim = MIN(src.size(), 64);
			for (int i = 0; i < lim; i++) {
				dst.push_back(_safe_variant_to_json(src[i], p_depth + 1));
			}
			return dst;
		}
		case Variant::DICTIONARY: {
			Dictionary src = p_val;
			Dictionary dst;
			int count = 0;
			for (const Variant *key = src.next(nullptr); key && count < 64; key = src.next(key), count++) {
				dst[String(*key)] = _safe_variant_to_json(src[*key], p_depth + 1);
			}
			return dst;
		}
		default:
			return ProtocolSchema::to_json_compatible(p_val);
	}
}

// ---------------------------------------------------------------------------
// Live ScriptLanguage stack + locals capture
// ---------------------------------------------------------------------------

Vector<DebuggerService::CapturedStackFrame> DebuggerService::_capture_live_script_stack(bool p_include_locals, bool p_include_members) {
	Vector<CapturedStackFrame> frames;

	int lang_count = ScriptServer::get_language_count();
	for (int l = 0; l < lang_count; l++) {
		ScriptLanguage *lang = ScriptServer::get_language(l);
		if (!lang) {
			continue;
		}
		int depth = lang->debug_get_stack_level_count();
		if (depth <= 0) {
			continue;
		}
		for (int i = 0; i < depth; i++) {
			CapturedStackFrame frame;
			frame.file = lang->debug_get_stack_level_source(i);
			frame.line = lang->debug_get_stack_level_line(i);
			frame.function = lang->debug_get_stack_level_function(i);

			if (p_include_locals) {
				List<String> local_names;
				List<Variant> local_values;
				lang->debug_get_stack_level_locals(i, &local_names, &local_values, 32, 3);
				List<String>::Element *ne = local_names.front();
				List<Variant>::Element *ve = local_values.front();
				while (ne && ve) {
					frame.locals[ne->get()] = _safe_variant_to_json(ve->get(), 0);
					ne = ne->next();
					ve = ve->next();
				}
			}

			if (p_include_members && i == 0) {
				List<String> member_names;
				List<Variant> member_values;
				lang->debug_get_stack_level_members(i, &member_names, &member_values, 32, 2);
				List<String>::Element *ne = member_names.front();
				List<Variant>::Element *ve = member_values.front();
				int count = 0;
				while (ne && ve && count < 32) {
					frame.members[ne->get()] = _safe_variant_to_json(ve->get(), 0);
					ne = ne->next();
					ve = ve->next();
					count++;
				}
			}

			frames.push_back(frame);
		}
	}

	// Fallback via ScriptServer::capture_script_backtraces if language stack was empty.
	if (frames.is_empty() && ScriptServer::are_languages_initialized()) {
		Vector<Ref<ScriptBacktrace>> backtraces = ScriptServer::capture_script_backtraces(p_include_locals);
		for (int b = 0; b < backtraces.size(); b++) {
			const Ref<ScriptBacktrace> &bt = backtraces[b];
			if (bt.is_null() || bt->is_empty()) {
				continue;
			}
			for (int i = 0; i < bt->get_frame_count(); i++) {
				CapturedStackFrame frame;
				frame.file = bt->get_frame_file(i);
				frame.line = bt->get_frame_line(i);
				frame.function = bt->get_frame_function(i);
				if (p_include_locals) {
					int lc = bt->get_local_variable_count(i);
					for (int k = 0; k < lc; k++) {
						frame.locals[bt->get_local_variable_name(i, k)] = _safe_variant_to_json(bt->get_local_variable_value(i, k), 0);
					}
				}
				frames.push_back(frame);
			}
		}
	}

	return frames;
}

// ---------------------------------------------------------------------------
// ErrorHandler callback
// ---------------------------------------------------------------------------

void DebuggerService::_on_error_handler(void *p_self, const char *p_func, const char *p_file, int p_line, const char *p_error, const char *p_rationale, bool p_editor_notify, ErrorHandlerType p_type) {
	static thread_local bool in_error_handler = false;
	if (in_error_handler || !p_self) {
		return;
	}
	in_error_handler = true;
	static_cast<DebuggerService *>(p_self)->_record_in_process_error(p_func, p_file, p_line, p_error, p_rationale, p_type);
	in_error_handler = false;
}

void DebuggerService::_record_in_process_error(const char *p_func, const char *p_file, int p_line, const char *p_error, const char *p_rationale, ErrorHandlerType p_type) {
	CapturedDiagnostic diag;
	diag.timestamp_msec = OS::get_singleton() ? OS::get_singleton()->get_ticks_msec() : 0;
	diag.source = "in_process";
	diag.function = p_func ? String::utf8(p_func) : String();
	diag.file = p_file ? String::utf8(p_file) : String();
	diag.line = p_line;

	String err_str = p_error ? String::utf8(p_error) : String();
	String rat_str = p_rationale ? String::utf8(p_rationale) : String();
	diag.message = rat_str.is_empty() ? err_str : (err_str.is_empty() ? rat_str : (rat_str + " (" + err_str + ")"));
	diag.rationale = rat_str;

	// Capture live script stack + locals BEFORE the VM unwinds!
	diag.stack_trace = _capture_live_script_stack(true, true);

	switch (p_type) {
		case ERR_HANDLER_SCRIPT:
			diag.severity = "error";
			diag.type = "script";
			diag.code = "RUNTIME_SCRIPT_ERROR";
			break;
		case ERR_HANDLER_SHADER:
			diag.severity = "error";
			diag.type = "shader";
			diag.code = "SHADER_COMPILE_ERROR";
			break;
		case ERR_HANDLER_WARNING:
			diag.severity = "warning";
			diag.type = "warning";
			diag.code = "ENGINE_WARNING";
			break;
		case ERR_HANDLER_ERROR:
		default:
			diag.severity = "error";
			diag.type = "error";
			// Detect shader compilation errors emitted through ERR_PRINT / _err_print_error.
			if (diag.message.contains("SHADER ERROR") || diag.file.contains("shader_compiler") || diag.file.ends_with(".gdshader")) {
				diag.type = "shader";
				diag.code = "SHADER_COMPILE_ERROR";
			} else if (!diag.stack_trace.is_empty() && (diag.file.begins_with("res://") || diag.function == "push_error")) {
				diag.type = "script";
				diag.code = "RUNTIME_SCRIPT_ERROR";
			} else {
				diag.code = "ENGINE_ERROR";
			}
			break;
	}

	// Determine canonical script / target location.
	if (diag.file.begins_with("res://") || diag.file.ends_with(".gd") || diag.file.ends_with(".gdshader")) {
		diag.script = diag.file;
	} else if (!diag.stack_trace.is_empty()) {
		diag.script = diag.stack_trace[0].file;
		if (diag.type == "script" || diag.code == "RUNTIME_SCRIPT_ERROR") {
			if (diag.line <= 0 || !diag.file.begins_with("res://")) {
				diag.line = diag.stack_trace[0].line;
			}
			if (diag.function.is_empty() || diag.function == "push_error") {
				diag.function = diag.stack_trace[0].function;
			}
		}
	}

	// If no live stack frames were captured (e.g., GDScript parse/compile error), synthesize frame 0 from file:line.
	if (diag.stack_trace.is_empty() && !diag.script.is_empty()) {
		CapturedStackFrame f;
		f.file = diag.script;
		f.line = diag.line;
		f.function = diag.function;
		diag.stack_trace.push_back(f);
	}

	String target_file = diag.script.is_empty() ? diag.file : diag.script;
	if (!target_file.is_empty() && diag.line > 0) {
		diag.target = target_file + ":" + itos(diag.line);
	} else if (!target_file.is_empty()) {
		diag.target = target_file;
	} else {
		diag.target = diag.function;
	}

	MutexLock lock(capture_mutex);
	_push_diagnostic_locked(diag);
}

void DebuggerService::_record_in_process_log(const String &p_text, bool p_err) {
	CapturedLog entry;
	entry.timestamp_msec = OS::get_singleton() ? OS::get_singleton()->get_ticks_msec() : 0;
	entry.source = "in_process";
	entry.level = p_err ? "error" : "info";
	entry.text = p_text;

	MutexLock lock(capture_mutex);
	_push_log_locked(entry);
}

void DebuggerService::_push_diagnostic_locked(const CapturedDiagnostic &p_diag) {
	CapturedDiagnostic copy = p_diag;
	copy.seq = next_diag_seq++;
	if (diagnostics_ring.size() < MAX_DIAGNOSTICS_RING) {
		diagnostics_ring.resize(MAX_DIAGNOSTICS_RING);
	}
	if (diag_count < MAX_DIAGNOSTICS_RING) {
		int idx = (diag_head + diag_count) % MAX_DIAGNOSTICS_RING;
		diagnostics_ring.write[idx] = copy;
		diag_count++;
	} else {
		diagnostics_ring.write[diag_head] = copy;
		diag_head = (diag_head + 1) % MAX_DIAGNOSTICS_RING;
	}
}

void DebuggerService::_push_log_locked(const CapturedLog &p_log) {
	CapturedLog copy = p_log;
	copy.seq = next_log_seq++;
	if (logs_ring.size() < MAX_LOGS_RING) {
		logs_ring.resize(MAX_LOGS_RING);
	}
	if (log_count < MAX_LOGS_RING) {
		int idx = (log_head + log_count) % MAX_LOGS_RING;
		logs_ring.write[idx] = copy;
		log_count++;
	} else {
		logs_ring.write[log_head] = copy;
		log_head = (log_head + 1) % MAX_LOGS_RING;
	}
}

uint64_t DebuggerService::get_current_diagnostic_seq() const {
	MutexLock lock(capture_mutex);
	return next_diag_seq - 1;
}

Vector<DebuggerService::CapturedDiagnostic> DebuggerService::get_diagnostics_since(uint64_t p_since_seq, bool p_include_warnings, const String &p_source_filter) const {
	Vector<CapturedDiagnostic> out;
	MutexLock lock(capture_mutex);
	for (int i = 0; i < diag_count; i++) {
		const CapturedDiagnostic &d = diagnostics_ring[(diag_head + i) % MAX_DIAGNOSTICS_RING];
		if (d.seq <= p_since_seq) {
			continue;
		}
		if (!p_include_warnings && d.severity == "warning") {
			continue;
		}
		if (!p_source_filter.is_empty() && p_source_filter != "all" && d.source != p_source_filter) {
			continue;
		}
		out.push_back(d);
	}
	return out;
}

void DebuggerService::clear_captured_data() {
	MutexLock lock(capture_mutex);
	diagnostics_ring.clear();
	diag_head = 0;
	diag_count = 0;
	logs_ring.clear();
	log_head = 0;
	log_count = 0;
}

// ---------------------------------------------------------------------------
// Out-of-process EditorDebuggerServer helpers
// ---------------------------------------------------------------------------

void DebuggerService::_stop_server_internal(bool p_kill_child) {
	for (int i = 0; i < remote_sessions.size(); i++) {
		if (remote_sessions[i].peer.is_valid()) {
			remote_sessions[i].peer->close();
		}
	}
	remote_sessions.clear();

	if (debug_server.is_valid()) {
		if (debug_server->is_active()) {
			debug_server->stop();
		}
		debug_server.unref();
	}

	if (p_kill_child && has_child_pid && OS::get_singleton()) {
		if (OS::get_singleton()->is_process_running(child_pid)) {
			OS::get_singleton()->kill(child_pid);
		}
		has_child_pid = false;
		child_pid = 0;
	}
}

void DebuggerService::_handle_remote_message(RemoteSession &p_session, const String &p_msg, uint64_t p_thread_id, const Array &p_data, Array &r_decoded_messages, Array &r_new_errors, Array &r_new_outputs) {
	Dictionary event;
	event["session_id"] = p_session.id;
	event["thread_id"] = (int64_t)p_thread_id;
	event["message"] = p_msg;

	if (p_msg == "set_pid" && !p_data.is_empty()) {
		p_session.remote_pid = (int64_t)p_data[0];
		event["pid"] = p_session.remote_pid;
	} else if (p_msg == "debug_enter") {
		p_session.breaked = true;
		p_session.can_debug = p_data.size() > 0 ? bool(p_data[0]) : false;
		p_session.break_reason = p_data.size() > 1 ? String(p_data[1]) : String();
		event["can_debug"] = p_session.can_debug;
		event["reason"] = p_session.break_reason;
	} else if (p_msg == "debug_exit") {
		p_session.breaked = false;
		p_session.break_reason = String();
	} else if (p_msg == "error") {
		DebuggerMarshalls::OutputError oe;
		if (oe.deserialize(p_data)) {
			CapturedDiagnostic diag;
			diag.timestamp_msec = OS::get_singleton() ? OS::get_singleton()->get_ticks_msec() : 0;
			diag.source = "remote";
			diag.severity = oe.warning ? "warning" : "error";
			diag.type = oe.warning ? "warning" : (oe.source_file.begins_with("res://") ? "script" : "error");
			diag.code = oe.warning ? "ENGINE_WARNING" : (oe.source_file.begins_with("res://") ? "RUNTIME_SCRIPT_ERROR" : "ENGINE_ERROR");
			diag.file = oe.source_file;
			diag.script = oe.source_file.begins_with("res://") ? oe.source_file : String();
			diag.line = oe.source_line;
			diag.function = oe.source_func;
			diag.message = oe.error_descr.is_empty() ? oe.error : oe.error_descr;
			diag.rationale = oe.error;
			for (int i = 0; i < oe.callstack.size(); i++) {
				CapturedStackFrame frame;
				frame.file = oe.callstack[i].file;
				frame.line = oe.callstack[i].line;
				frame.function = oe.callstack[i].func;
				if (diag.script.is_empty() && frame.file.begins_with("res://")) {
					diag.script = frame.file;
				}
				diag.stack_trace.push_back(frame);
			}
			String tf = diag.script.is_empty() ? diag.file : diag.script;
			diag.target = (!tf.is_empty() && diag.line > 0) ? (tf + ":" + itos(diag.line)) : tf;

			{
				MutexLock lock(capture_mutex);
				_push_diagnostic_locked(diag);
				diag.seq = next_diag_seq - 1;
			}
			Dictionary dd = diag.to_dict();
			r_new_errors.push_back(dd);
			event["error"] = dd;
		}
	} else if (p_msg == "output" && p_data.size() >= 2) {
		Array strings = p_data[0];
		Array types = p_data[1];
		Array entries;
		int count = MIN(strings.size(), types.size());
		for (int i = 0; i < count; i++) {
			CapturedLog log_entry;
			log_entry.timestamp_msec = OS::get_singleton() ? OS::get_singleton()->get_ticks_msec() : 0;
			log_entry.source = "remote";
			int t = (int)types[i];
			switch (t) {
				case RemoteDebugger::MESSAGE_TYPE_ERROR:
					log_entry.level = "error";
					break;
				case RemoteDebugger::MESSAGE_TYPE_LOG_RICH:
					log_entry.level = "rich";
					break;
				case RemoteDebugger::MESSAGE_TYPE_EDITOR:
					log_entry.level = "editor";
					break;
				default:
					log_entry.level = "info";
					break;
			}
			log_entry.text = String(strings[i]);
			{
				MutexLock lock(capture_mutex);
				_push_log_locked(log_entry);
				log_entry.seq = next_log_seq - 1;
			}
			Dictionary ld = log_entry.to_dict();
			entries.push_back(ld);
			r_new_outputs.push_back(ld);
		}
		event["entries"] = entries;
	} else if (p_msg == "stack_dump") {
		DebuggerMarshalls::ScriptStackDump dump;
		if (dump.deserialize(p_data)) {
			Array frames;
			for (const ScriptLanguage::StackInfo &si : dump.frames) {
				Dictionary fd;
				fd["file"] = si.file;
				fd["line"] = si.line;
				fd["function"] = si.func;
				frames.push_back(fd);
			}
			p_session.last_stack_dump = frames;
			event["frames"] = frames;
		}
	} else if (p_msg == "stack_frame_var") {
		DebuggerMarshalls::ScriptStackVariable var;
		if (var.deserialize(p_data)) {
			Dictionary vd;
			vd["name"] = var.name;
			vd["value"] = _safe_variant_to_json(var.value);
			vd["type"] = var.type;
			vd["var_type"] = var.var_type;
			vd["type_hint"] = var.type_hint;
			p_session.last_stack_vars[var.name] = vd;
			event["variable"] = vd;
		}
	} else if (p_msg == "performance:profile_names") {
		p_session.performance_names.clear();
		for (int i = 0; i < p_data.size(); i++) {
			p_session.performance_names.push_back(String(p_data[i]));
		}
		event["monitor_names"] = _safe_variant_to_json(p_data);
	} else if (p_msg == "performance:profile_frame") {
		Dictionary mon;
		for (int i = 0; i < p_data.size(); i++) {
			String mname;
			if (i < Performance::MONITOR_MAX && Performance::get_singleton()) {
				mname = Performance::get_singleton()->get_monitor_name(Performance::Monitor(i));
			} else if (i - Performance::MONITOR_MAX < p_session.performance_names.size()) {
				mname = p_session.performance_names[i - Performance::MONITOR_MAX];
			} else {
				mname = "monitor_" + itos(i);
			}
			mon[mname] = double(p_data[i]);
		}
		p_session.last_performance_monitors = mon;
		event["monitors"] = mon;
	} else if (p_msg == "servers:function_signature") {
		ServersDebugger::ScriptFunctionSignature sig;
		if (sig.deserialize(p_data)) {
			p_session.profiler_signatures[sig.id] = String(sig.name);
			event["sig_id"] = sig.id;
			event["name"] = String(sig.name);
		}
	} else if (p_msg == "servers:profile_frame" || p_msg == "servers:profile_total") {
		ServersDebugger::ServersProfilerFrame frame;
		if (frame.deserialize(p_data)) {
			Dictionary fd;
			fd["frame_number"] = frame.frame_number;
			fd["frame_time"] = frame.frame_time;
			fd["process_time"] = frame.process_time;
			fd["physics_time"] = frame.physics_time;
			fd["physics_frame_time"] = frame.physics_frame_time;
			fd["script_time"] = frame.script_time;

			Array servers_arr;
			for (const ServersDebugger::ServerInfo &srv : frame.servers) {
				Dictionary sd;
				sd["name"] = String(srv.name);
				Dictionary funcs;
				for (const ServersDebugger::ServerFunctionInfo &fi : srv.functions) {
					funcs[String(fi.name)] = fi.time;
				}
				sd["functions"] = funcs;
				servers_arr.push_back(sd);
			}
			fd["servers"] = servers_arr;

			Array script_funcs;
			for (int i = 0; i < frame.script_functions.size(); i++) {
				const ServersDebugger::ScriptFunctionInfo &sfi = frame.script_functions[i];
				Dictionary sfd;
				String sig_name = p_session.profiler_signatures.has(sfi.sig_id) ? p_session.profiler_signatures[sfi.sig_id] : ("sig_" + itos(sfi.sig_id));
				sfd["signature"] = sig_name;
				sfd["call_count"] = sfi.call_count;
				sfd["total_time"] = sfi.total_time;
				sfd["self_time"] = sfi.self_time;
				sfd["internal_time"] = sfi.internal_time;
				script_funcs.push_back(sfd);
			}
			fd["script_functions"] = script_funcs;

			if (p_session.last_profile_frames.size() < RemoteSession::MAX_REMOTE_PROFILE_FRAMES) {
				p_session.last_profile_frames.resize(RemoteSession::MAX_REMOTE_PROFILE_FRAMES);
			}
			if (p_session.profile_frames_count < RemoteSession::MAX_REMOTE_PROFILE_FRAMES) {
				int idx = (p_session.profile_frames_head + p_session.profile_frames_count) % RemoteSession::MAX_REMOTE_PROFILE_FRAMES;
				p_session.last_profile_frames.write[idx] = fd;
				p_session.profile_frames_count++;
			} else {
				p_session.last_profile_frames.write[p_session.profile_frames_head] = fd;
				p_session.profile_frames_head = (p_session.profile_frames_head + 1) % RemoteSession::MAX_REMOTE_PROFILE_FRAMES;
			}
			event["profile_frame"] = fd;
		}
	} else if (p_msg == "visual:profile_frame") {
		ServersDebugger::VisualProfilerFrame frame;
		if (frame.deserialize(p_data)) {
			Dictionary vf;
			vf["frame_number"] = (int64_t)frame.frame_number;
			Array areas;
			for (int i = 0; i < frame.areas.size(); i++) {
				Dictionary ad;
				ad["name"] = String(frame.areas[i].name);
				ad["cpu_msec"] = frame.areas[i].cpu_msec;
				ad["gpu_msec"] = frame.areas[i].gpu_msec;
				areas.push_back(ad);
			}
			vf["areas"] = areas;
			if (p_session.last_visual_frames.size() < RemoteSession::MAX_REMOTE_PROFILE_FRAMES) {
				p_session.last_visual_frames.resize(RemoteSession::MAX_REMOTE_PROFILE_FRAMES);
			}
			if (p_session.visual_frames_count < RemoteSession::MAX_REMOTE_PROFILE_FRAMES) {
				int idx = (p_session.visual_frames_head + p_session.visual_frames_count) % RemoteSession::MAX_REMOTE_PROFILE_FRAMES;
				p_session.last_visual_frames.write[idx] = vf;
				p_session.visual_frames_count++;
			} else {
				p_session.last_visual_frames.write[p_session.visual_frames_head] = vf;
				p_session.visual_frames_head = (p_session.visual_frames_head + 1) % RemoteSession::MAX_REMOTE_PROFILE_FRAMES;
			}
			event["visual_frame"] = vf;
		}
	} else if (p_msg == "servers:memory_usage") {
		ServersDebugger::ResourceUsage usage;
		if (usage.deserialize(p_data)) {
			Array items;
			int64_t total_vram = 0;
			for (const ServersDebugger::ResourceInfo &ri : usage.infos) {
				Dictionary rd;
				rd["path"] = ri.path;
				rd["format"] = ri.format;
				rd["type"] = ri.type;
				rd["vram"] = ri.vram;
				total_vram += ri.vram;
				items.push_back(rd);
			}
			Dictionary vm;
			vm["total_vram_bytes"] = total_vram;
			vm["resources"] = items;
			p_session.last_vmem = vm;
			event["memory_usage"] = vm;
		}
	} else if (p_msg == "scene:scene_tree") {
#ifdef DEBUG_ENABLED
		SceneDebuggerTree tree;
		tree.deserialize(p_data);
		Array nodes;
		for (const SceneDebuggerTree::RemoteNode &rn : tree.nodes) {
			Dictionary nd;
			nd["id"] = (int64_t)rn.id;
			nd["name"] = rn.name;
			nd["class"] = rn.type_name;
			nd["child_count"] = rn.child_count;
			nd["scene_file_path"] = rn.scene_file_path;
			nodes.push_back(nd);
		}
		p_session.last_scene_tree = nodes;
		event["scene_tree"] = nodes;
#endif
	} else if (p_msg == "scene:inspect_objects" || p_msg == "scene:inspect_object") {
#ifdef DEBUG_ENABLED
		Array objs_arr = (p_msg == "scene:inspect_object") ? Array{ p_data } : p_data;
		Array decoded;
		for (int i = 0; i < objs_arr.size(); i++) {
			if (objs_arr[i].get_type() != Variant::ARRAY) {
				continue;
			}
			SceneDebuggerObject sdo;
			sdo.deserialize(objs_arr[i]);
			Dictionary od;
			od["id"] = (int64_t)sdo.id;
			od["class"] = sdo.class_name;
			Dictionary props;
			for (const SceneDebuggerObject::SceneDebuggerProperty &pr : sdo.properties) {
				props[pr.first.name] = _safe_variant_to_json(pr.second);
			}
			od["properties"] = props;
			decoded.push_back(od);
		}
		p_session.last_inspected_objects = decoded;
		event["objects"] = decoded;
#endif
	} else if (p_msg == "evaluation_return") {
		p_session.has_eval_result = true;
		p_session.last_eval_result = _safe_variant_to_json(p_data);
		event["evaluation"] = p_session.last_eval_result;
	} else {
		event["data"] = _safe_variant_to_json(p_data);
	}

	r_decoded_messages.push_back(event);
}

// ---------------------------------------------------------------------------
// Command specifications
// ---------------------------------------------------------------------------

Vector<AuthoringCommandSpec> DebuggerService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	{
		AuthoringCommandSpec s;
		s.cmd = "debug.start_server";
		s.summary = "Start headless EditorDebuggerServer listening on tcp:// or ws:// for remote Godot instances.";
		Dictionary props;
		props["uri"] = string_prop("Listen URI, e.g. 'tcp://127.0.0.1:6007' (default).");
		props["port"] = integer_prop("Optional port shortcut (used when uri is omitted).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.stop_server";
		s.summary = "Stop headless EditorDebuggerServer and close active remote debug sessions.";
		Dictionary props;
		props["kill_child"] = boolean_prop("Also terminate any child process launched via debug.run_project (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.run_project";
		s.summary = "Launch a child Godot process connected to the headless debugger server via --remote-debug.";
		Dictionary props;
		props["project_path"] = string_prop("Project directory path (defaults to current project root).");
		props["scene_path"] = string_prop("Optional scene path (res://...) to run.");
		props["executable_path"] = string_prop("Optional executable path (defaults to current binary).");
		props["remote_uri"] = string_prop("Remote debugger URI (defaults to active debug server URI).");
		props["headless"] = boolean_prop("Pass --headless to child process (default true).");
		props["extra_args"] = array_prop(string_prop(), "Extra CLI arguments.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.poll";
		s.summary = "Poll headless EditorDebuggerServer and decode remote errors, output, stack dumps, monitors, and profiler frames.";
		Dictionary props;
		props["timeout_ms"] = integer_prop("Optional wait/poll budget in milliseconds (default 0, max 10000).");
		props["max_messages"] = integer_prop("Maximum messages to drain per poll call (default 256).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.get_diagnostics";
		s.summary = "Retrieve structured JSON runtime script/shader/engine errors, stack traces, local variables, and logs.";
		Dictionary props;
		props["since_seq"] = integer_prop("Only return diagnostics with seq > since_seq (default 0).");
		props["include_warnings"] = boolean_prop("Include ENGINE_WARNING diagnostics (default true).");
		props["include_logs"] = boolean_prop("Include captured log lines (default false).");
		props["source"] = string_prop("Filter source: 'all', 'in_process', or 'remote'.");
		props["clear"] = boolean_prop("Clear captured buffers after reading (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.get_stack_trace";
		s.summary = "Return the latest captured or live GDScript stack trace with local variables.";
		Dictionary props;
		props["include_locals"] = boolean_prop("Include local variables per frame (default true).");
		props["source"] = string_prop("Stack source: 'auto', 'in_process', or 'remote' (default 'auto').");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.get_metrics";
		s.summary = "Read live engine Performance monitors (FPS, frame/physics time, memory, objects, draw calls, physics counts).";
		Dictionary props;
		props["include_custom"] = boolean_prop("Include custom Performance monitors (default true).");
		props["include_daemon"] = boolean_prop("Include AuthoringDaemon telemetry counters and per-command latency stats (default true).");
		props["reset_daemon_stats"] = boolean_prop("Reset AuthoringDaemon telemetry counters after snapshotting (default false).");
		props["export_trace_path"] = string_prop("Optional output path (res:// or absolute) to export merged Chrome Trace / Perfetto JSON.");
		props["clear_trace"] = boolean_prop("Clear daemon and sim Chrome Trace rings after export (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.objectdb_snapshot";
		s.summary = "Take a structured snapshot of live ObjectDB instances, counts by class, and orphan nodes.";
		Dictionary props;
		props["include_objects"] = boolean_prop("Include individual object entries (default false).");
		props["class_filter"] = string_prop("Optional class name filter (exact or inheritance match).");
		props["max_objects"] = integer_prop("Maximum individual objects to return when include_objects is true (default 200).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.send_command";
		s.summary = "Send a remote debugger command (e.g. 'continue', 'break', 'get_stack_dump', 'scene:request_scene_tree') to a connected session.";
		Dictionary props;
		props["message"] = string_prop("Remote debugger message name.");
		props["data"] = array_prop(any_prop(), "Optional payload array.");
		props["session_index"] = integer_prop("Target remote session index (default 0).");
		s.args_schema = object(props, req("message"));
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "debug.clear";
		s.summary = "Clear all captured in-process and remote diagnostics and logs.";
		s.args_schema = object();
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

// ---------------------------------------------------------------------------
// Command execution
// ---------------------------------------------------------------------------

AuthoringOpResult DebuggerService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	ensure_in_process_hooks();

	if (p_cmd == "debug.start_server") {
		return _cmd_start_server(p_args, p_ctx);
	}
	if (p_cmd == "debug.stop_server") {
		return _cmd_stop_server(p_args, p_ctx);
	}
	if (p_cmd == "debug.run_project") {
		return _cmd_run_project(p_args, p_ctx);
	}
	if (p_cmd == "debug.poll") {
		return _cmd_poll(p_args, p_ctx);
	}
	if (p_cmd == "debug.get_diagnostics") {
		return _cmd_get_diagnostics(p_args, p_ctx);
	}
	if (p_cmd == "debug.get_stack_trace") {
		return _cmd_get_stack_trace(p_args, p_ctx);
	}
	if (p_cmd == "debug.get_metrics") {
		return _cmd_get_metrics(p_args, p_ctx);
	}
	if (p_cmd == "debug.objectdb_snapshot") {
		return _cmd_objectdb_snapshot(p_args, p_ctx);
	}
	if (p_cmd == "debug.send_command") {
		return _cmd_send_command(p_args, p_ctx);
	}
	if (p_cmd == "debug.clear") {
		return _cmd_clear(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, "DebuggerService does not handle command '" + p_cmd + "'.");
}

AuthoringOpResult DebuggerService::_cmd_start_server(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!EditorPaths::get_singleton()) {
		EditorPaths::create();
	}
	if (!EditorSettings::get_singleton()) {
		EditorSettings::create();
		created_editor_settings = true;
	}

	_stop_server_internal(false);

	String uri = p_args.get("uri", String());
	if (uri.is_empty()) {
		int port = (int)p_args.get("port", 6007);
		uri = vformat("tcp://127.0.0.1:%d", port);
	}

	String protocol = "tcp://";
	int sep = uri.find("://");
	if (sep != -1) {
		protocol = uri.substr(0, sep + 3);
	} else {
		uri = protocol + uri;
	}

	debug_server = EditorDebuggerServer::create(protocol);
	if (debug_server.is_null()) {
		EditorDebuggerServer::initialize();
		debug_server = EditorDebuggerServer::create(protocol);
	}
	if (debug_server.is_null()) {
		return AuthoringOpResult::failure("DEBUG_SERVER_ERROR", uri, "Unsupported debugger server protocol '" + protocol + "'.");
	}

	Error err = debug_server->start(uri);
	if (err != OK) {
		debug_server.unref();
		return AuthoringOpResult::failure("DEBUG_SERVER_ERROR", uri, vformat("Failed to start EditorDebuggerServer on '%s' (err=%d).", uri, (int)err));
	}

	last_remote_uri = debug_server->get_uri();
	Dictionary res;
	res["active"] = debug_server->is_active();
	res["uri"] = last_remote_uri;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_stop_server(const Dictionary &p_args, AuthoringContext &p_ctx) {
	bool kill_child = bool(p_args.get("kill_child", true));
	_stop_server_internal(kill_child);

	Dictionary res;
	res["stopped"] = true;
	res["killed_child"] = kill_child;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_run_project(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!OS::get_singleton()) {
		return AuthoringOpResult::failure("ENGINE_ERROR", "debug.run_project", "OS singleton unavailable.");
	}

	String project_path = p_args.get("project_path", p_ctx.project_root);
	if (project_path.is_empty() && p_ctx.session) {
		project_path = p_ctx.session->get_project_root();
	}
	if (project_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "project_path", "project_path is required when no project root is active.");
	}

	String remote_uri = p_args.get("remote_uri", String());
	if (remote_uri.is_empty()) {
		if (debug_server.is_valid() && debug_server->is_active()) {
			remote_uri = debug_server->get_uri();
		} else {
			// Auto-start server on default local port if not started yet.
			Dictionary start_args;
			start_args["uri"] = "tcp://127.0.0.1:6007";
			AuthoringOpResult start_res = _cmd_start_server(start_args, p_ctx);
			if (!start_res.ok) {
				return start_res;
			}
			remote_uri = last_remote_uri;
		}
	}

	String exec_path = p_args.get("executable_path", OS::get_singleton()->get_executable_path());
	bool headless = bool(p_args.get("headless", true));
	String scene_path = p_args.get("scene_path", String());

	List<String> cli_args;
	cli_args.push_back("--path");
	cli_args.push_back(project_path);
	if (headless) {
		cli_args.push_back("--headless");
	}
	cli_args.push_back("--remote-debug");
	cli_args.push_back(remote_uri);

	if (p_args.has("extra_args") && p_args["extra_args"].get_type() == Variant::ARRAY) {
		Array extra = p_args["extra_args"];
		for (int i = 0; i < extra.size(); i++) {
			cli_args.push_back(String(extra[i]));
		}
	}
	if (!scene_path.is_empty()) {
		cli_args.push_back(scene_path);
	}

	ProcessID pid = 0;
	Error err = OS::get_singleton()->create_process(exec_path, cli_args, &pid, false);
	if (err != OK) {
		return AuthoringOpResult::failure("PROCESS_LAUNCH_FAILED", exec_path, vformat("Failed to launch child process '%s' (err=%d).", exec_path, (int)err));
	}

	child_pid = pid;
	has_child_pid = true;
	child_project_path = project_path;

	Array args_arr;
	for (const String &a : cli_args) {
		args_arr.push_back(a);
	}

	Dictionary res;
	res["pid"] = (int64_t)pid;
	res["executable"] = exec_path;
	res["remote_uri"] = remote_uri;
	res["args"] = args_arr;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_poll(const Dictionary &p_args, AuthoringContext &p_ctx) {
	int timeout_ms = CLAMP((int)p_args.get("timeout_ms", 0), 0, 10000);
	int max_messages = CLAMP((int)p_args.get("max_messages", 256), 1, 4096);

	uint64_t start_ms = OS::get_singleton() ? OS::get_singleton()->get_ticks_msec() : 0;
	Array decoded_messages;
	Array new_errors;
	Array new_outputs;

	do {
		if (debug_server.is_valid() && debug_server->is_active()) {
			debug_server->poll();
			while (debug_server->is_connection_available()) {
				Ref<RemoteDebuggerPeer> peer = debug_server->take_connection();
				if (peer.is_valid()) {
					RemoteSession sess;
					sess.id = next_session_id++;
					sess.peer = peer;
					remote_sessions.push_back(sess);
				}
			}
		}

		for (int i = remote_sessions.size() - 1; i >= 0; i--) {
			RemoteSession &sess = remote_sessions.write[i];
			if (sess.peer.is_null()) {
				remote_sessions.remove_at(i);
				continue;
			}
			sess.peer->poll();
			while (sess.peer->has_message() && decoded_messages.size() < max_messages) {
				Array arr = sess.peer->get_message();
				if (arr.size() == 3 && arr[0].get_type() == Variant::STRING && arr[2].get_type() == Variant::ARRAY) {
					_handle_remote_message(sess, String(arr[0]), (uint64_t)(int64_t)arr[1], arr[2], decoded_messages, new_errors, new_outputs);
				}
			}
			if (!sess.peer->is_peer_connected() && !sess.peer->has_message()) {
				sess.peer->close();
				remote_sessions.remove_at(i);
			}
		}

		if (decoded_messages.size() > 0 || timeout_ms <= 0) {
			break;
		}
		if (OS::get_singleton()) {
			if ((int)(OS::get_singleton()->get_ticks_msec() - start_ms) >= timeout_ms) {
				break;
			}
			OS::get_singleton()->delay_usec(5000);
		} else {
			break;
		}
	} while (true);

	Array sessions_info;
	Dictionary latest_monitors;
	Array latest_stack;
	Array latest_profiles;
	Array latest_tree;
	Array latest_inspected;

	for (int i = 0; i < remote_sessions.size(); i++) {
		const RemoteSession &sess = remote_sessions[i];
		Dictionary sd;
		sd["session_id"] = sess.id;
		sd["connected"] = sess.peer.is_valid() && sess.peer->is_peer_connected();
		sd["remote_pid"] = sess.remote_pid;
		sd["breaked"] = sess.breaked;
		sd["break_reason"] = sess.break_reason;
		sessions_info.push_back(sd);

		if (!sess.last_performance_monitors.is_empty()) {
			latest_monitors = sess.last_performance_monitors;
		}
		if (!sess.last_stack_dump.is_empty()) {
			latest_stack = sess.last_stack_dump;
		}
		if (sess.profile_frames_count > 0) {
			latest_profiles.clear();
			for (int k = 0; k < sess.profile_frames_count; k++) {
				latest_profiles.push_back(sess.last_profile_frames[(sess.profile_frames_head + k) % RemoteSession::MAX_REMOTE_PROFILE_FRAMES]);
			}
		}
		if (!sess.last_scene_tree.is_empty()) {
			latest_tree = sess.last_scene_tree;
		}
		if (!sess.last_inspected_objects.is_empty()) {
			latest_inspected = sess.last_inspected_objects;
		}
	}

	bool child_running = has_child_pid && OS::get_singleton() && OS::get_singleton()->is_process_running(child_pid);

	Dictionary res;
	res["server_active"] = debug_server.is_valid() && debug_server->is_active();
	res["uri"] = debug_server.is_valid() ? debug_server->get_uri() : last_remote_uri;
	res["connected"] = !remote_sessions.is_empty();
	res["sessions_count"] = remote_sessions.size();
	res["sessions"] = sessions_info;
	res["messages_processed"] = decoded_messages.size();
	res["messages"] = decoded_messages;
	res["errors"] = new_errors;
	res["outputs"] = new_outputs;
	res["stack_trace"] = latest_stack;
	res["monitors"] = latest_monitors;
	res["profile_frames"] = latest_profiles;
	res["scene_tree"] = latest_tree;
	res["inspected_objects"] = latest_inspected;
	res["child_running"] = child_running;
	if (has_child_pid) {
		res["child_pid"] = (int64_t)child_pid;
	}
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_get_diagnostics(const Dictionary &p_args, AuthoringContext &p_ctx) {
	uint64_t since_seq = (uint64_t)MAX((int64_t)0, (int64_t)p_args.get("since_seq", 0));
	bool include_warnings = bool(p_args.get("include_warnings", true));
	bool include_logs = bool(p_args.get("include_logs", false));
	String source_filter = p_args.get("source", String("all"));
	bool do_clear = bool(p_args.get("clear", false));

	Vector<CapturedDiagnostic> diags = get_diagnostics_since(since_seq, include_warnings, source_filter);
	Array diag_arr;
	int error_count = 0;
	int warning_count = 0;
	for (int i = 0; i < diags.size(); i++) {
		if (diags[i].severity == "warning") {
			warning_count++;
		} else {
			error_count++;
		}
		diag_arr.push_back(diags[i].to_dict());
	}

	Dictionary res;
	res["diagnostics"] = diag_arr;
	res["count"] = diag_arr.size();
	res["error_count"] = error_count;
	res["warning_count"] = warning_count;
	res["last_seq"] = (int64_t)get_current_diagnostic_seq();

	if (include_logs) {
		Array logs_arr;
		MutexLock lock(capture_mutex);
		for (int i = 0; i < log_count; i++) {
			const CapturedLog &entry = logs_ring[(log_head + i) % MAX_LOGS_RING];
			if (source_filter != "all" && entry.source != source_filter) {
				continue;
			}
			logs_arr.push_back(entry.to_dict());
		}
		res["logs"] = logs_arr;
	}

	if (do_clear) {
		clear_captured_data();
	}

	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_get_stack_trace(const Dictionary &p_args, AuthoringContext &p_ctx) {
	bool include_locals = bool(p_args.get("include_locals", true));
	String source = p_args.get("source", String("auto"));

	Array frames_arr;
	String resolved_source = "none";
	String last_error_message;
	String last_error_code;

	// 1. Live in-process script stack if currently inside script execution.
	if (source == "auto" || source == "in_process") {
		Vector<CapturedStackFrame> live = _capture_live_script_stack(include_locals, false);
		if (!live.is_empty()) {
			resolved_source = "in_process_live";
			for (int i = 0; i < live.size(); i++) {
				frames_arr.push_back(live[i].to_dict());
			}
		}
	}

	// 2. Most recent captured in-process diagnostic with a stack trace.
	if (frames_arr.is_empty() && (source == "auto" || source == "in_process")) {
		MutexLock lock(capture_mutex);
		for (int i = diag_count - 1; i >= 0; i--) {
			const CapturedDiagnostic &d = diagnostics_ring[(diag_head + i) % MAX_DIAGNOSTICS_RING];
			if (d.source == "in_process" && !d.stack_trace.is_empty()) {
				resolved_source = "in_process_captured";
				last_error_message = d.message;
				last_error_code = d.code;
				for (int j = 0; j < d.stack_trace.size(); j++) {
					Dictionary fd = d.stack_trace[j].to_dict();
					if (!include_locals) {
						fd.erase("locals");
						fd.erase("members");
					}
					frames_arr.push_back(fd);
				}
				break;
			}
		}
	}

	// 3. Remote session stack dump or remote error stack.
	if (frames_arr.is_empty() && (source == "auto" || source == "remote")) {
		for (int i = 0; i < remote_sessions.size(); i++) {
			if (!remote_sessions[i].last_stack_dump.is_empty()) {
				resolved_source = "remote_session";
				frames_arr = remote_sessions[i].last_stack_dump;
				break;
			}
		}
		if (frames_arr.is_empty()) {
			MutexLock lock(capture_mutex);
			for (int i = diag_count - 1; i >= 0; i--) {
				const CapturedDiagnostic &d = diagnostics_ring[(diag_head + i) % MAX_DIAGNOSTICS_RING];
				if (d.source == "remote" && !d.stack_trace.is_empty()) {
					resolved_source = "remote_captured";
					last_error_message = d.message;
					last_error_code = d.code;
					for (int j = 0; j < d.stack_trace.size(); j++) {
						frames_arr.push_back(d.stack_trace[j].to_dict());
					}
					break;
				}
			}
		}
	}

	Dictionary res;
	res["source"] = resolved_source;
	res["frame_count"] = frames_arr.size();
	res["stack_trace"] = frames_arr;
	if (!last_error_message.is_empty()) {
		res["error_message"] = last_error_message;
		res["error_code"] = last_error_code;
	}
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_get_metrics(const Dictionary &p_args, AuthoringContext &p_ctx) {
	Performance *perf = Performance::get_singleton();
	if (!perf) {
		return AuthoringOpResult::failure("ENGINE_ERROR", "debug.get_metrics", "Performance singleton is not initialized.");
	}

	bool include_custom = bool(p_args.get("include_custom", true));
	bool include_daemon = bool(p_args.get("include_daemon", true));
	bool reset_daemon_stats = bool(p_args.get("reset_daemon_stats", false));
	String export_trace_path = String(p_args.get("export_trace_path", String())).strip_edges();
	bool clear_trace = bool(p_args.get("clear_trace", false));

	Dictionary monitors;
	for (int i = 0; i < Performance::MONITOR_MAX; i++) {
		Performance::Monitor m = static_cast<Performance::Monitor>(i);
		String name = perf->get_monitor_name(m);
		monitors[name] = perf->get_monitor(m);
	}

	Dictionary time_group;
	time_group["fps"] = perf->get_monitor(Performance::TIME_FPS);
	time_group["process"] = perf->get_monitor(Performance::TIME_PROCESS);
	time_group["physics_process"] = perf->get_monitor(Performance::TIME_PHYSICS_PROCESS);
	time_group["navigation_process"] = perf->get_monitor(Performance::TIME_NAVIGATION_PROCESS);
	time_group["daemon_loop_bypassed"] = (AuthoringDaemon::get_singleton() && AuthoringDaemon::get_singleton()->is_active());
	time_group["uptime_msec"] = OS::get_singleton() ? (int64_t)OS::get_singleton()->get_ticks_msec() : (int64_t)0;

	double static_bytes_d = perf->get_monitor(Performance::MEMORY_STATIC);
	int64_t proc_rss = 0;
	int64_t proc_peak_rss = 0;
	_query_process_rss_bytes(proc_rss, proc_peak_rss);
	int64_t untracked_rss = MAX((int64_t)0, proc_rss - (int64_t)static_bytes_d);

	Dictionary mem_group;
	mem_group["static_bytes"] = static_bytes_d;
	mem_group["static_max_bytes"] = perf->get_monitor(Performance::MEMORY_STATIC_MAX);
	mem_group["message_buffer_max_bytes"] = perf->get_monitor(Performance::MEMORY_MESSAGE_BUFFER_MAX);
	mem_group["video_mem_bytes"] = perf->get_monitor(Performance::RENDER_VIDEO_MEM_USED);
	mem_group["texture_mem_bytes"] = perf->get_monitor(Performance::RENDER_TEXTURE_MEM_USED);
	mem_group["buffer_mem_bytes"] = perf->get_monitor(Performance::RENDER_BUFFER_MEM_USED);
	mem_group["process_rss_bytes"] = proc_rss;
	mem_group["process_peak_rss_bytes"] = proc_peak_rss;
	mem_group["untracked_rss_bytes"] = untracked_rss;

	Dictionary obj_group;
	obj_group["object_count"] = (int64_t)perf->get_monitor(Performance::OBJECT_COUNT);
	obj_group["resource_count"] = (int64_t)perf->get_monitor(Performance::OBJECT_RESOURCE_COUNT);
	obj_group["node_count"] = (int64_t)perf->get_monitor(Performance::OBJECT_NODE_COUNT);
	obj_group["orphan_node_count"] = (int64_t)perf->get_monitor(Performance::OBJECT_ORPHAN_NODE_COUNT);

	Dictionary render_group;
	render_group["total_objects_in_frame"] = (int64_t)perf->get_monitor(Performance::RENDER_TOTAL_OBJECTS_IN_FRAME);
	render_group["total_primitives_in_frame"] = (int64_t)perf->get_monitor(Performance::RENDER_TOTAL_PRIMITIVES_IN_FRAME);
	render_group["total_draw_calls_in_frame"] = (int64_t)perf->get_monitor(Performance::RENDER_TOTAL_DRAW_CALLS_IN_FRAME);
	if (RenderingServer::get_singleton()) {
		render_group["video_adapter"] = RenderingServer::get_singleton()->get_video_adapter_name();
		render_group["video_vendor"] = RenderingServer::get_singleton()->get_video_adapter_vendor();
	}

	Dictionary phys2d_group;
	phys2d_group["active_objects"] = (int64_t)perf->get_monitor(Performance::PHYSICS_2D_ACTIVE_OBJECTS);
	phys2d_group["collision_pairs"] = (int64_t)perf->get_monitor(Performance::PHYSICS_2D_COLLISION_PAIRS);
	phys2d_group["island_count"] = (int64_t)perf->get_monitor(Performance::PHYSICS_2D_ISLAND_COUNT);

	Dictionary phys3d_group;
	phys3d_group["active_objects"] = (int64_t)perf->get_monitor(Performance::PHYSICS_3D_ACTIVE_OBJECTS);
	phys3d_group["collision_pairs"] = (int64_t)perf->get_monitor(Performance::PHYSICS_3D_COLLISION_PAIRS);
	phys3d_group["island_count"] = (int64_t)perf->get_monitor(Performance::PHYSICS_3D_ISLAND_COUNT);

	Dictionary res;
	res["time"] = time_group;
	res["memory"] = mem_group;
	res["objects"] = obj_group;
	res["render"] = render_group;
	res["physics_2d"] = phys2d_group;
	res["physics_3d"] = phys3d_group;
	res["monitors"] = monitors;
	res["sim"] = SimCaptureService::get_telemetry_snapshot();
	if (include_daemon) {
		res["daemon"] = AuthoringDaemon::get_singleton() ? AuthoringDaemon::get_singleton()->get_telemetry_dict(reset_daemon_stats) : Dictionary();
	}

	if (include_custom) {
		Dictionary custom;
		TypedArray<StringName> custom_names = perf->get_custom_monitor_names();
		for (int i = 0; i < custom_names.size(); i++) {
			StringName cn = custom_names[i];
			custom[String(cn)] = _safe_variant_to_json(perf->get_custom_monitor(cn));
		}
		res["custom_monitors"] = custom;
	}

	if (!export_trace_path.is_empty()) {
		String resolved_trace_path = export_trace_path;
		if (resolved_trace_path.begins_with("res://") && p_ctx.session) {
			resolved_trace_path = p_ctx.session->resolve_path(resolved_trace_path);
		} else if ((resolved_trace_path.begins_with("res://") || resolved_trace_path.begins_with("user://")) && ProjectSettings::get_singleton()) {
			resolved_trace_path = ProjectSettings::get_singleton()->globalize_path(resolved_trace_path);
		}
		resolved_trace_path = resolved_trace_path.simplify_path();
		String parent_dir = resolved_trace_path.get_base_dir();
		if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
			DirAccess::make_dir_recursive_absolute(parent_dir);
		}

		Array merged_events;
		if (AuthoringDaemon::get_singleton()) {
			Array daemon_events = AuthoringDaemon::get_singleton()->get_trace_events(clear_trace);
			for (int i = 0; i < daemon_events.size(); i++) {
				merged_events.push_back(daemon_events[i]);
			}
		}
		Array sim_events = SimCaptureService::get_trace_events(clear_trace);
		for (int i = 0; i < sim_events.size(); i++) {
			merged_events.push_back(sim_events[i]);
		}

		Dictionary trace_doc;
		trace_doc["traceEvents"] = merged_events;
		trace_doc["displayTimeUnit"] = "ms";
		String trace_json = JSON::stringify(trace_doc, "", false, true);

		Error ferr = OK;
		Ref<FileAccess> tf = FileAccess::open(resolved_trace_path, FileAccess::WRITE, &ferr);
		if (ferr != OK || tf.is_null()) {
			return AuthoringOpResult::failure("TRACE_EXPORT_FAILED", resolved_trace_path, vformat("Failed to write Chrome Trace JSON to '%s' (err=%d).", resolved_trace_path, (int)ferr));
		}
		tf->store_string(trace_json);
		tf->close();

		res["trace_export_path"] = resolved_trace_path;
		res["trace_exported_events"] = merged_events.size();
	}

	return AuthoringOpResult::success(res);
}

namespace {
struct ObjectDBSnapshotState {
	bool include_objects = false;
	String class_filter;
	int max_objects = 200;

	int64_t total_objects = 0;
	int64_t node_count = 0;
	int64_t orphan_node_count = 0;
	int64_t resource_count = 0;
	HashMap<String, int64_t> by_class;
	Array objects;
};

void _objectdb_snapshot_callback(Object *p_obj, void *p_userdata) {
	if (!p_obj || !p_userdata) {
		return;
	}
	ObjectDBSnapshotState *st = static_cast<ObjectDBSnapshotState *>(p_userdata);
	String cls = p_obj->get_class();

	st->total_objects++;
	if (!st->by_class.has(cls)) {
		st->by_class[cls] = 1;
	} else {
		st->by_class[cls] += 1;
	}

	const Node *node = Object::cast_to<Node>(p_obj);
	const Resource *res = node ? nullptr : Object::cast_to<Resource>(p_obj);
	if (node) {
		st->node_count++;
		if (!node->is_inside_tree()) {
			st->orphan_node_count++;
		}
	} else if (res) {
		st->resource_count++;
	}

	if (st->include_objects && st->objects.size() < st->max_objects) {
		if (!st->class_filter.is_empty() && cls != st->class_filter && !p_obj->is_class(st->class_filter)) {
			return;
		}
		Dictionary od;
		od["id"] = (int64_t)p_obj->get_instance_id();
		od["class"] = cls;
		if (node) {
			od["name"] = String(node->get_name());
			od["inside_tree"] = node->is_inside_tree();
			if (node->is_inside_tree()) {
				od["path"] = String(node->get_path());
			}
		} else if (res) {
			if (!res->get_path().is_empty()) {
				od["path"] = res->get_path();
			}
			if (!res->get_name().is_empty()) {
				od["name"] = res->get_name();
			}
		}
		st->objects.push_back(od);
	}
}
} // namespace

AuthoringOpResult DebuggerService::_cmd_objectdb_snapshot(const Dictionary &p_args, AuthoringContext &p_ctx) {
	ObjectDBSnapshotState st;
	st.include_objects = bool(p_args.get("include_objects", false));
	st.class_filter = p_args.get("class_filter", String());
	st.max_objects = CLAMP((int)p_args.get("max_objects", 200), 1, 5000);

	ObjectDB::debug_objects(&_objectdb_snapshot_callback, &st);

	Dictionary by_class_dict;
	struct ClassCount {
		String name;
		int64_t count = 0;
		bool operator<(const ClassCount &p_other) const {
			return count == p_other.count ? name < p_other.name : count > p_other.count;
		}
	};
	Vector<ClassCount> sorted;
	for (const KeyValue<String, int64_t> &kv : st.by_class) {
		by_class_dict[kv.key] = kv.value;
		ClassCount cc;
		cc.name = kv.key;
		cc.count = kv.value;
		sorted.push_back(cc);
	}
	sorted.sort();

	Array top_classes;
	int top_n = MIN(sorted.size(), 25);
	for (int i = 0; i < top_n; i++) {
		Dictionary tc;
		tc["class"] = sorted[i].name;
		tc["count"] = sorted[i].count;
		top_classes.push_back(tc);
	}

	Dictionary res;
	res["total_objects"] = st.total_objects;
	res["objectdb_count"] = ObjectDB::get_object_count();
	res["node_count"] = st.node_count;
	res["orphan_node_count"] = st.orphan_node_count;
	res["resource_count"] = st.resource_count;
	res["unique_classes"] = sorted.size();
	res["top_classes"] = top_classes;
	res["by_class"] = by_class_dict;
	if (st.include_objects) {
		res["objects"] = st.objects;
	}
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_send_command(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String msg = p_args.get("message", String());
	if (msg.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "message", "message must be a non-empty string.");
	}
	int session_index = (int)p_args.get("session_index", 0);
	if (session_index < 0 || session_index >= remote_sessions.size()) {
		return AuthoringOpResult::failure("NO_REMOTE_SESSION", "session_index", vformat("Remote debug session %d is not connected (active sessions: %d).", session_index, remote_sessions.size()));
	}
	RemoteSession &sess = remote_sessions.write[session_index];
	if (sess.peer.is_null() || !sess.peer->is_peer_connected()) {
		return AuthoringOpResult::failure("NO_REMOTE_SESSION", "session_index", "Remote debug peer is disconnected.");
	}

	Array data = p_args.has("data") && p_args["data"].get_type() == Variant::ARRAY ? Array(p_args["data"]) : Array();
	Array packet;
	packet.push_back(msg);
	packet.push_back((uint64_t)1); // main thread id
	packet.push_back(data);

	Error err = sess.peer->put_message(packet);
	if (err != OK) {
		return AuthoringOpResult::failure("DEBUG_SEND_FAILED", msg, vformat("Failed to send message '%s' (err=%d).", msg, (int)err));
	}

	Dictionary res;
	res["sent"] = true;
	res["message"] = msg;
	res["session_id"] = sess.id;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult DebuggerService::_cmd_clear(const Dictionary &p_args, AuthoringContext &p_ctx) {
	clear_captured_data();
	Dictionary res;
	res["cleared"] = true;
	return AuthoringOpResult::success(res);
}

void register_debugger_service() {
	AuthoringServiceRegistry::register_service(memnew(DebuggerService));
}
