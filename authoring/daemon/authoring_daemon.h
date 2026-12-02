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

#include <atomic>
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

	// Lifecycle hooks called from Main::start() / Main::iteration() / Main::cleanup().
	bool start();
	// Returns true when the engine should exit.
	bool step_iteration();
	void shutdown();

	AuthoringDaemon() = default;
	~AuthoringDaemon();
};
