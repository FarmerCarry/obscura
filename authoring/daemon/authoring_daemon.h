/**************************************************************************/
/*  authoring_daemon.h                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"
#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"
#include "core/templates/hash_map.h"

#include <atomic>
#include <climits>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

class AuthoringDaemon {
public:
	enum Mode {
		MODE_NONE = 0,
		MODE_STDIO,
		MODE_SOCKET,
		MODE_EXEC,
		MODE_EXEC_FILE,
	};

	struct IncomingMessage {
		std::string payload;
		bool content_length_framed = false;
		intptr_t client_socket = -1; // -1 for stdio
		std::shared_ptr<std::promise<void>> done_promise;
	};

private:
	static AuthoringDaemon *singleton;

	Mode mode = MODE_NONE;
	String socket_endpoint; // e.g. "127.0.0.1:7777", "127.0.0.1:0", "/tmp/godot.sock", or "C:/.../agent.sock"
	String exec_payload;
	String exec_file_path;
	String project_override;

	AuthoringSession session;
	bool initialized = false;
	bool exec_completed = false;
	int exit_code = 0;
	std::atomic<bool> stop_requested{ false };
	std::atomic<bool> stdin_eof{ false };

	// Thread-safe incoming message queue (populated by stdio/socket reader thread, drained on Godot main thread).
	std::mutex queue_mutex;
	std::condition_variable queue_cv;
	std::deque<IncomingMessage> incoming_queue;
	std::thread io_thread;

	// Socket listener state (POSIX fd or Windows SOCKET cast to intptr_t).
	intptr_t listen_socket = -1;
	bool is_unix_socket = false;
	String bound_socket_path;
	String bound_host;
	int bound_port = 0;
	String discovery_file_path;

	// Low-overhead request/command telemetry state (main thread).
	struct CmdPerfStats {
		static constexpr int SAMPLE_CAP = 64;
		uint64_t count = 0;
		uint64_t errors = 0;
		uint64_t total_usec = 0;
		uint64_t min_usec = UINT64_MAX;
		uint64_t max_usec = 0;
		uint64_t last_usec = 0;
		uint64_t samples[SAMPLE_CAP] = {};
		int sample_head = 0;
		int sample_count = 0;

		void record(uint64_t p_usec, bool p_ok) {
			count++;
			if (!p_ok) {
				errors++;
			}
			total_usec += p_usec;
			if (p_usec < min_usec) {
				min_usec = p_usec;
			}
			if (p_usec > max_usec) {
				max_usec = p_usec;
			}
			last_usec = p_usec;
			samples[sample_head] = p_usec;
			sample_head = (sample_head + 1) % SAMPLE_CAP;
			if (sample_count < SAMPLE_CAP) {
				sample_count++;
			}
		}
	};

	struct TelemetryState {
		uint64_t requests_total = 0;
		uint64_t ops_total = 0;
		uint64_t errors_total = 0;
		uint64_t rollbacks_total = 0;
		uint64_t parse_usec_total = 0;
		uint64_t exec_usec_total = 0;
		uint64_t serialize_usec_total = 0;
		uint64_t rollback_usec_total = 0;
		HashMap<String, CmdPerfStats> per_command;
	};
	TelemetryState telemetry;

	struct TraceEvent {
		String name;
		String cat;
		uint64_t ts = 0;
		uint64_t dur = 0;
		int64_t pid = 0;
		int64_t tid = 0;
		String req_id;
		int op_index = -1;
		bool ok = true;
	};

	struct TraceRing {
		static constexpr int CAPACITY = 2048;
		TraceEvent events[CAPACITY];
		int head = 0;
		int count = 0;

		void push(const String &p_name, const String &p_cat, uint64_t p_ts, uint64_t p_dur, int64_t p_pid, int64_t p_tid, const String &p_req_id, int p_op_index, bool p_ok) {
			TraceEvent &e = events[head];
			e.name = p_name;
			e.cat = p_cat;
			e.ts = p_ts;
			e.dur = p_dur;
			e.pid = p_pid;
			e.tid = p_tid;
			e.req_id = p_req_id;
			e.op_index = p_op_index;
			e.ok = p_ok;
			head = (head + 1) % CAPACITY;
			if (count < CAPACITY) {
				count++;
			}
		}

		void clear() {
			for (int i = 0; i < CAPACITY; i++) {
				events[i] = TraceEvent();
			}
			head = 0;
			count = 0;
		}
	};
	TraceRing trace_ring;

	void record_trace_event(const String &p_name, const String &p_cat, uint64_t p_ts, uint64_t p_dur, const String &p_req_id, int p_op_index, bool p_ok);

	bool start_stdio_reader();
	bool start_socket_server();
	void stdio_reader_loop();
	void socket_accept_loop();
	void handle_socket_client(intptr_t p_client_fd);

	void write_stdio_response(const std::string &p_json, bool p_content_length_framed);
	static bool send_all_socket(intptr_t p_fd, const char *p_data, size_t p_len);
	void write_socket_response(intptr_t p_client_fd, const std::string &p_json, bool p_content_length_framed);

	void write_discovery_file();
	void remove_discovery_file();

	bool process_raw_message(const IncomingMessage &p_msg);

public:
	static AuthoringDaemon *get_singleton();
	static void create();
	static void destroy();

	void configure_stdio();
	void configure_socket(const String &p_endpoint);
	void configure_exec(const String &p_payload);
	void configure_exec_file(const String &p_file_path);
	void set_project_override(const String &p_project_path);

	Mode get_mode() const { return mode; }
	bool is_active() const { return mode != MODE_NONE; }
	int get_exit_code() const { return exit_code; }

	// Executes a single parsed DaemonRequest through the transactional service pipeline.
	DaemonResponse execute_request(const DaemonRequest &p_req);

	// Returns low-overhead daemon request/op/per-command latency telemetry.
	Dictionary get_telemetry_dict(bool p_reset = false);

	// Returns bounded Chrome Trace / Perfetto span events recorded by the daemon.
	Array get_trace_events(bool p_clear = false);

	// Lifecycle hooks called from Main::start() / Main::iteration() / Main::cleanup().
	bool start();
	// Returns true when the engine should exit.
	bool step_iteration();
	void shutdown();

	AuthoringDaemon() = default;
	~AuthoringDaemon();
};
