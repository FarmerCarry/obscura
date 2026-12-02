/**************************************************************************/
/*  authoring_daemon.cpp                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring_daemon.h"

#include "authoring/core/stdout_isolation.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/os/os.h"

#include <chrono>
#include <cstdio>
#include <cstring>

#ifdef WINDOWS_ENABLED
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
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
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace {

#ifdef WINDOWS_ENABLED
static void close_native_socket(intptr_t p_fd) {
	if (p_fd >= 0 && static_cast<SOCKET>(p_fd) != INVALID_SOCKET) {
		::closesocket(static_cast<SOCKET>(p_fd));
	}
}
static int recv_native_socket(intptr_t p_fd, char *p_buf, int p_len) {
	return ::recv(static_cast<SOCKET>(p_fd), p_buf, p_len, 0);
}
static int send_native_socket(intptr_t p_fd, const char *p_buf, int p_len) {
	return ::send(static_cast<SOCKET>(p_fd), p_buf, p_len, 0);
}
#else
static void close_native_socket(intptr_t p_fd) {
	if (p_fd >= 0) {
		::close(static_cast<int>(p_fd));
	}
}
static int recv_native_socket(intptr_t p_fd, char *p_buf, int p_len) {
	return static_cast<int>(::recv(static_cast<int>(p_fd), p_buf, static_cast<size_t>(p_len), 0));
}
static int send_native_socket(intptr_t p_fd, const char *p_buf, int p_len) {
	return static_cast<int>(::send(static_cast<int>(p_fd), p_buf, static_cast<size_t>(p_len), 0));
}
#endif

static bool starts_with_ci(const std::string &p_str, const char *p_prefix) {
	size_t n = std::strlen(p_prefix);
	if (p_str.size() < n) {
		return false;
	}
	for (size_t i = 0; i < n; i++) {
		char a = p_str[i];
		char b = p_prefix[i];
		if (a >= 'A' && a <= 'Z') {
			a = static_cast<char>(a - 'A' + 'a');
		}
		if (b >= 'A' && b <= 'Z') {
			b = static_cast<char>(b - 'A' + 'a');
		}
		if (a != b) {
			return false;
		}
	}
	return true;
}

static std::string trim_ascii(const std::string &p_s) {
	size_t start = 0;
	while (start < p_s.size() && (p_s[start] == ' ' || p_s[start] == '\t' || p_s[start] == '\r' || p_s[start] == '\n')) {
		start++;
	}
	size_t end = p_s.size();
	while (end > start && (p_s[end - 1] == ' ' || p_s[end - 1] == '\t' || p_s[end - 1] == '\r' || p_s[end - 1] == '\n')) {
		end--;
	}
	return p_s.substr(start, end - start);
}

// Reads one line ending in '\n' from a FILE* stream. Returns false on EOF before any bytes read.
static bool read_file_line(FILE *p_stream, std::string &r_line) {
	r_line.clear();
	int ch = 0;
	while ((ch = std::fgetc(p_stream)) != EOF) {
		r_line.push_back(static_cast<char>(ch));
		if (ch == '\n') {
			return true;
		}
	}
	return !r_line.empty();
}

static bool read_file_exact(FILE *p_stream, size_t p_len, std::string &r_out) {
	r_out.resize(p_len);
	size_t got = 0;
	while (got < p_len) {
		size_t n = std::fread(&r_out[got], 1, p_len - got, p_stream);
		if (n == 0) {
			return false;
		}
		got += n;
	}
	return true;
}

struct SocketBufferedReader {
	intptr_t fd = -1;
	std::string buf;

	bool read_line(std::string &r_line) {
		r_line.clear();
		while (true) {
			size_t nl = buf.find('\n');
			if (nl != std::string::npos) {
				r_line = buf.substr(0, nl + 1);
				buf.erase(0, nl + 1);
				return true;
			}
			char tmp[4096];
			int n = recv_native_socket(fd, tmp, sizeof(tmp));
			if (n <= 0) {
				if (!buf.empty()) {
					r_line = buf;
					buf.clear();
					return true;
				}
				return false;
			}
			buf.append(tmp, static_cast<size_t>(n));
		}
	}

	bool read_exact(size_t p_len, std::string &r_out) {
		while (buf.size() < p_len) {
			char tmp[4096];
			int n = recv_native_socket(fd, tmp, sizeof(tmp));
			if (n <= 0) {
				return false;
			}
			buf.append(tmp, static_cast<size_t>(n));
		}
		r_out = buf.substr(0, p_len);
		buf.erase(0, p_len);
		return true;
	}
};

} // namespace

AuthoringDaemon *AuthoringDaemon::singleton = nullptr;

AuthoringDaemon *AuthoringDaemon::get_singleton() {
	return singleton;
}

void AuthoringDaemon::create() {
	if (!singleton) {
		singleton = memnew(AuthoringDaemon);
	}
}

void AuthoringDaemon::destroy() {
	if (singleton) {
		singleton->shutdown();
		memdelete(singleton);
		singleton = nullptr;
	}
}

AuthoringDaemon::~AuthoringDaemon() {
	shutdown();
}

void AuthoringDaemon::configure_stdio() {
	mode = MODE_STDIO;
}

void AuthoringDaemon::configure_socket(const String &p_endpoint) {
	mode = MODE_SOCKET;
	socket_endpoint = p_endpoint;
}

void AuthoringDaemon::configure_exec(const String &p_payload) {
	mode = MODE_EXEC;
	exec_payload = p_payload;
}

void AuthoringDaemon::configure_exec_file(const String &p_file_path) {
	mode = MODE_EXEC_FILE;
	exec_file_path = p_file_path;
}

void AuthoringDaemon::set_project_override(const String &p_project_path) {
	project_override = p_project_path;
}

bool AuthoringDaemon::send_all_socket(intptr_t p_fd, const char *p_data, size_t p_len) {
	size_t sent = 0;
	while (sent < p_len) {
		int n = send_native_socket(p_fd, p_data + sent, static_cast<int>(p_len - sent));
		if (n <= 0) {
			return false;
		}
		sent += static_cast<size_t>(n);
	}
	return true;
}

void AuthoringDaemon::write_stdio_response(const std::string &p_json, bool p_content_length_framed) {
	if (p_content_length_framed) {
		std::string frame = "Content-Length: " + std::to_string(p_json.size()) + "\r\n\r\n" + p_json;
		AuthoringStdoutIsolation::write_protocol_bytes(frame.data(), frame.size());
	} else {
		std::string frame = p_json + "\n";
		AuthoringStdoutIsolation::write_protocol_bytes(frame.data(), frame.size());
	}
	AuthoringStdoutIsolation::flush_protocol();
}

void AuthoringDaemon::write_socket_response(intptr_t p_client_fd, const std::string &p_json, bool p_content_length_framed) {
	if (p_content_length_framed) {
		std::string frame = "Content-Length: " + std::to_string(p_json.size()) + "\r\n\r\n" + p_json;
		send_all_socket(p_client_fd, frame.data(), frame.size());
	} else {
		std::string frame = p_json + "\n";
		send_all_socket(p_client_fd, frame.data(), frame.size());
	}
}

void AuthoringDaemon::stdio_reader_loop() {
	std::string line;
	while (!stop_requested.load()) {
		if (!read_file_line(stdin, line)) {
			break;
		}
		std::string trimmed = trim_ascii(line);
		if (trimmed.empty()) {
			continue;
		}

		IncomingMessage msg;
		msg.client_socket = -1;

		if (starts_with_ci(trimmed, "content-length:")) {
			size_t content_length = 0;
			std::string val_str = trim_ascii(trimmed.substr(15));
			content_length = static_cast<size_t>(std::strtoull(val_str.c_str(), nullptr, 10));
			// Read remaining header lines until blank line.
			while (read_file_line(stdin, line)) {
				if (trim_ascii(line).empty()) {
					break;
				}
			}
			if (content_length == 0 || !read_file_exact(stdin, content_length, msg.payload)) {
				break;
			}
			msg.content_length_framed = true;
		} else {
			msg.payload = trimmed;
			msg.content_length_framed = false;
		}

		{
			std::lock_guard<std::mutex> lock(queue_mutex);
			incoming_queue.push_back(std::move(msg));
		}
		queue_cv.notify_one();
	}

	stdin_eof.store(true);
	queue_cv.notify_all();
}

void AuthoringDaemon::handle_socket_client(intptr_t p_client_fd) {
	SocketBufferedReader reader;
	reader.fd = p_client_fd;
	std::string line;
	while (!stop_requested.load()) {
		if (!reader.read_line(line)) {
			break;
		}
		std::string trimmed = trim_ascii(line);
		if (trimmed.empty()) {
			continue;
		}

		IncomingMessage msg;
		msg.client_socket = p_client_fd;

		if (starts_with_ci(trimmed, "content-length:")) {
			size_t content_length = static_cast<size_t>(std::strtoull(trim_ascii(trimmed.substr(15)).c_str(), nullptr, 10));
			while (reader.read_line(line)) {
				if (trim_ascii(line).empty()) {
					break;
				}
			}
			if (content_length == 0 || !reader.read_exact(content_length, msg.payload)) {
				break;
			}
			msg.content_length_framed = true;
		} else {
			msg.payload = trimmed;
			msg.content_length_framed = false;
		}

		auto done = std::make_shared<std::promise<void>>();
		auto fut = done->get_future();
		msg.done_promise = done;

		{
			std::lock_guard<std::mutex> lock(queue_mutex);
			incoming_queue.push_back(std::move(msg));
		}
		queue_cv.notify_one();

		// Wait until the main thread finishes executing the request and sending the socket response.
		while (!stop_requested.load()) {
			if (fut.wait_for(std::chrono::milliseconds(10)) == std::future_status::ready) {
				break;
			}
		}
	}

	close_native_socket(p_client_fd);
}

void AuthoringDaemon::socket_accept_loop() {
	while (!stop_requested.load()) {
		struct sockaddr_storage addr;
		socklen_t addr_len = sizeof(addr);
#ifdef WINDOWS_ENABLED
		SOCKET client = ::accept(static_cast<SOCKET>(listen_socket), reinterpret_cast<struct sockaddr *>(&addr), &addr_len);
		if (client == INVALID_SOCKET) {
			if (stop_requested.load()) {
				break;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}
		intptr_t client_fd = static_cast<intptr_t>(client);
#else
		int client = ::accept(static_cast<int>(listen_socket), reinterpret_cast<struct sockaddr *>(&addr), &addr_len);
		if (client < 0) {
			if (stop_requested.load()) {
				break;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}
		intptr_t client_fd = static_cast<intptr_t>(client);
#endif
		// Handle client connection sequentially on io_thread (or could spawn detached thread;
		// sequential per connection avoids unbounded thread growth while keeping client sessions clean).
		handle_socket_client(client_fd);
	}
}

void AuthoringDaemon::write_discovery_file() {
	String root = session.get_project_root();
	if (root.is_empty()) {
		return;
	}
	String dot_godot = root.path_join(".godot");
	if (!DirAccess::dir_exists_absolute(dot_godot)) {
		DirAccess::make_dir_recursive_absolute(dot_godot);
	}
	discovery_file_path = dot_godot.path_join("agent_daemon.json");

	Dictionary d;
	d["pid"] = int64_t(OS::get_singleton()->get_process_id());
	d["project_root"] = root;
	d["protocol"] = "ndjson+content-length";
	if (is_unix_socket) {
		d["transport"] = "unix";
		d["socket_path"] = bound_socket_path;
		d["endpoint"] = bound_socket_path;
	} else {
		d["transport"] = "tcp";
		d["host"] = bound_host;
		d["port"] = bound_port;
		d["endpoint"] = vformat("%s:%d", bound_host, bound_port);
	}

	Ref<FileAccess> f = FileAccess::open(discovery_file_path, FileAccess::WRITE);
	if (f.is_valid()) {
		f->store_string(JSON::stringify(d, "  ", false, true));
		f->close();
	}
}

void AuthoringDaemon::remove_discovery_file() {
	if (!discovery_file_path.is_empty() && FileAccess::exists(discovery_file_path)) {
		DirAccess::remove_absolute(discovery_file_path);
	}
	discovery_file_path = String();
	if (is_unix_socket && !bound_socket_path.is_empty() && FileAccess::exists(bound_socket_path)) {
		DirAccess::remove_absolute(bound_socket_path);
	}
}

bool AuthoringDaemon::start_stdio_reader() {
	io_thread = std::thread(&AuthoringDaemon::stdio_reader_loop, this);
	return true;
}

bool AuthoringDaemon::start_socket_server() {
#ifdef WINDOWS_ENABLED
	WSADATA wsa_data;
	WSAStartup(MAKEWORD(2, 2), &wsa_data);
#endif

	String ep = socket_endpoint.strip_edges();
	if (ep.begins_with("tcp://")) {
		ep = ep.trim_prefix("tcp://");
	}

	// Determine TCP vs AF_UNIX:
	// TCP if "127.0.0.1:<port>", "localhost:<port>", "0.0.0.0:<port>", or ":<port>".
	bool want_tcp = false;
	String host = "127.0.0.1";
	int port = 0;

	if (ep.begins_with("127.0.0.1:") || ep.begins_with("localhost:") || ep.begins_with("0.0.0.0:") || ep.begins_with(":")) {
		int colon = ep.rfind_char(':');
		String h = ep.substr(0, colon);
		String p = ep.substr(colon + 1);
		if (p.is_valid_int()) {
			want_tcp = true;
			host = (h.is_empty() || h == "localhost") ? String("127.0.0.1") : h;
			port = p.to_int();
		}
	} else if (ep.is_empty()) {
		want_tcp = true;
		host = "127.0.0.1";
		port = 0;
	}

	if (want_tcp) {
		is_unix_socket = false;
#ifdef WINDOWS_ENABLED
		SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (s == INVALID_SOCKET) {
			return false;
		}
		int opt = 1;
		::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&opt), sizeof(opt));
#else
		int s = ::socket(AF_INET, SOCK_STREAM, 0);
		if (s < 0) {
			return false;
		}
		int opt = 1;
		::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif
		struct sockaddr_in addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_port = htons(static_cast<uint16_t>(port));
		::inet_pton(AF_INET, host.utf8().get_data(), &addr.sin_addr);

		if (::bind(s, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0) {
			close_native_socket(static_cast<intptr_t>(s));
			return false;
		}
		if (::listen(s, 16) != 0) {
			close_native_socket(static_cast<intptr_t>(s));
			return false;
		}

		struct sockaddr_in actual;
		socklen_t actual_len = sizeof(actual);
		if (::getsockname(s, reinterpret_cast<struct sockaddr *>(&actual), &actual_len) == 0) {
			port = ntohs(actual.sin_port);
		}
		listen_socket = static_cast<intptr_t>(s);
		bound_host = host;
		bound_port = port;
	} else {
		is_unix_socket = true;
		String sock_path = ep;
		if (sock_path.begins_with("unix://")) {
			sock_path = sock_path.trim_prefix("unix://");
		}
		sock_path = session.resolve_path(sock_path);
		String parent_dir = sock_path.get_base_dir();
		if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
			DirAccess::make_dir_recursive_absolute(parent_dir);
		}
		if (FileAccess::exists(sock_path)) {
			DirAccess::remove_absolute(sock_path);
		}

#ifdef WINDOWS_ENABLED
		SOCKET s = ::socket(AF_UNIX, SOCK_STREAM, 0);
		if (s == INVALID_SOCKET) {
			return false;
		}
#else
		int s = ::socket(AF_UNIX, SOCK_STREAM, 0);
		if (s < 0) {
			return false;
		}
#endif
		struct sockaddr_un addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sun_family = AF_UNIX;
		CharString utf8_path = sock_path.utf8();
		if (static_cast<size_t>(utf8_path.length()) >= sizeof(addr.sun_path)) {
			close_native_socket(static_cast<intptr_t>(s));
			return false;
		}
		std::memcpy(addr.sun_path, utf8_path.get_data(), static_cast<size_t>(utf8_path.length()) + 1);

		if (::bind(s, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0) {
			close_native_socket(static_cast<intptr_t>(s));
			return false;
		}
		if (::listen(s, 16) != 0) {
			close_native_socket(static_cast<intptr_t>(s));
			return false;
		}
		listen_socket = static_cast<intptr_t>(s);
		bound_socket_path = sock_path;
	}

	write_discovery_file();
	io_thread = std::thread(&AuthoringDaemon::socket_accept_loop, this);
	return true;
}

DaemonResponse AuthoringDaemon::execute_request(const DaemonRequest &p_req) {
	DaemonResponse resp;
	resp.id = p_req.id;
	resp.ok = true;

	AuthoringContext ctx;
	ctx.project_root = session.get_project_root();
	ctx.atomic_batch = p_req.atomic;
	ctx.session = &session;

	if (p_req.atomic) {
		session.transaction().begin();
	}

	for (int i = 0; i < p_req.ops.size(); i++) {
		const DaemonOp &op = p_req.ops[i];
		ctx.current_op_index = i;

		// Built-in daemon shutdown command (for graceful warm socket teardown).
		if (op.cmd == "system.shutdown") {
			stop_requested.store(true);
			Dictionary res_d;
			res_d["shutting_down"] = true;
			resp.results.push_back(res_d);
			continue;
		}

		AuthoringService *svc = AuthoringServiceRegistry::find_service_for_command(op.cmd);
		if (!svc) {
			AuthoringDiagnostic diag;
			diag.op_index = i;
			diag.code = "UNKNOWN_COMMAND";
			diag.target = op.cmd;
			diag.message = vformat("No registered AuthoringService handles command '%s'.", op.cmd);
			resp.diagnostics.push_back(diag);
			resp.results.push_back(Variant());
			resp.ok = false;
			if (p_req.atomic) {
				break;
			}
			continue;
		}

		AuthoringCommandSpec spec;
		if (AuthoringServiceRegistry::find_command_spec(op.cmd, spec)) {
			AuthoringDiagnostic arg_err;
			if (!ProtocolSchema::validate_args(spec, op.args, arg_err)) {
				arg_err.op_index = i;
				resp.diagnostics.push_back(arg_err);
				resp.results.push_back(Variant());
				resp.ok = false;
				if (p_req.atomic) {
					break;
				}
				continue;
			}
		}

		AuthoringOpResult op_res = svc->execute(op.cmd, op.args, ctx);
		for (int d = 0; d < op_res.diagnostics.size(); d++) {
			AuthoringDiagnostic diag = op_res.diagnostics[d];
			if (diag.op_index < 0) {
				diag.op_index = i;
			}
			resp.diagnostics.push_back(diag);
		}
		for (int a = 0; a < op_res.artifacts.size(); a++) {
			resp.artifacts.push_back(op_res.artifacts[a]);
		}
		resp.results.push_back(ProtocolSchema::to_json_compatible(op_res.result));

		if (!op_res.ok) {
			resp.ok = false;
			if (p_req.atomic) {
				break;
			}
		}
	}

	if (p_req.atomic) {
		if (resp.ok) {
			session.transaction().commit();
		} else {
			session.transaction().rollback();
			session.close_all_scenes();
		}
	}

	return resp;
}

bool AuthoringDaemon::process_raw_message(const IncomingMessage &p_msg) {
	String json_str = String::utf8(p_msg.payload.data(), static_cast<int>(p_msg.payload.size()));
	DaemonRequest req;
	AuthoringDiagnostic parse_err;
	Error err = ProtocolSchema::parse_request(json_str, req, parse_err);

	DaemonResponse resp;
	if (err != OK) {
		resp.id = req.id;
		resp.ok = false;
		resp.diagnostics.push_back(parse_err);
	} else {
		resp = execute_request(req);
	}

	String out_json = req.is_jsonrpc ? resp.to_jsonrpc_json(req.raw_id) : resp.to_json();
	CharString utf8 = out_json.utf8();
	std::string out_bytes(utf8.get_data(), static_cast<size_t>(utf8.length()));

	if (p_msg.client_socket >= 0) {
		write_socket_response(p_msg.client_socket, out_bytes, p_msg.content_length_framed);
	} else {
		write_stdio_response(out_bytes, p_msg.content_length_framed);
	}

	return resp.ok;
}

bool AuthoringDaemon::start() {
	if (mode == MODE_NONE) {
		return true;
	}
	if (initialized) {
		return true;
	}

	if (!project_override.is_empty()) {
		session.set_project_root(project_override);
	} else if (ProjectSettings::get_singleton()) {
		String res_path = ProjectSettings::get_singleton()->get_resource_path();
		if (!res_path.is_empty()) {
			session.set_project_root(res_path);
		}
	}

	if (mode == MODE_STDIO) {
		AuthoringStdoutIsolation::activate();
		if (!start_stdio_reader()) {
			return false;
		}
	} else if (mode == MODE_SOCKET) {
		if (!start_socket_server()) {
			ERR_PRINT(vformat("AuthoringDaemon: Failed to bind daemon socket '%s'.", socket_endpoint));
			return false;
		}
		// Emit readiness JSON announcement on isolated protocol stdout if stdout isolation is active,
		// or stderr otherwise, so launchers know the exact bound endpoint immediately.
		Dictionary ready;
		ready["event"] = "daemon_ready";
		ready["transport"] = is_unix_socket ? "unix" : "tcp";
		ready["endpoint"] = is_unix_socket ? bound_socket_path : vformat("%s:%d", bound_host, bound_port);
		ready["discovery_file"] = discovery_file_path;
		ready["pid"] = int64_t(OS::get_singleton()->get_process_id());
		String ready_json = JSON::stringify(ready, "", false, true);
		if (AuthoringStdoutIsolation::is_isolated()) {
			CharString utf8 = ready_json.utf8();
			write_stdio_response(std::string(utf8.get_data(), static_cast<size_t>(utf8.length())), false);
		} else {
			print_line(ready_json);
			std::fflush(stdout);
			std::fflush(stderr);
		}
	} else if (mode == MODE_EXEC || mode == MODE_EXEC_FILE) {
		AuthoringStdoutIsolation::activate();
	}

	initialized = true;
	return true;
}

bool AuthoringDaemon::step_iteration() {
	if (mode == MODE_NONE) {
		return false;
	}

	if (mode == MODE_EXEC) {
		if (!exec_completed) {
			exec_completed = true;
			IncomingMessage msg;
			CharString utf8 = exec_payload.utf8();
			msg.payload.assign(utf8.get_data(), static_cast<size_t>(utf8.length()));
			msg.content_length_framed = false;
			msg.client_socket = -1;
			bool ok = process_raw_message(msg);
			exit_code = ok ? 0 : 1;
			OS::get_singleton()->set_exit_code(exit_code);
		}
		return true;
	}

	if (mode == MODE_EXEC_FILE) {
		if (!exec_completed) {
			exec_completed = true;
			String file_path = exec_file_path;
			if (!FileAccess::exists(file_path)) {
				file_path = session.resolve_path(exec_file_path);
			}
			if (!FileAccess::exists(file_path)) {
				DaemonResponse resp;
				resp.id = "exec_file";
				resp.ok = false;
				AuthoringDiagnostic diag;
				diag.op_index = -1;
				diag.code = "FILE_NOT_FOUND";
				diag.target = exec_file_path;
				diag.message = vformat("Exec file '%s' not found.", exec_file_path);
				resp.diagnostics.push_back(diag);
				CharString utf8 = resp.to_json().utf8();
				write_stdio_response(std::string(utf8.get_data(), static_cast<size_t>(utf8.length())), false);
				exit_code = 1;
				OS::get_singleton()->set_exit_code(exit_code);
				return true;
			}

			String content = FileAccess::get_file_as_string(file_path).strip_edges();
			bool all_ok = true;
			// Support either a single multi-line JSON object OR NDJSON (multiple JSON objects, one per line).
			Ref<JSON> probe;
			probe.instantiate();
			if (probe->parse(content) == OK) {
				IncomingMessage msg;
				CharString utf8 = content.utf8();
				msg.payload.assign(utf8.get_data(), static_cast<size_t>(utf8.length()));
				all_ok = process_raw_message(msg);
			} else {
				Vector<String> lines = content.split("\n", false);
				for (int i = 0; i < lines.size(); i++) {
					String ln = lines[i].strip_edges();
					if (ln.is_empty()) {
						continue;
					}
					IncomingMessage msg;
					CharString utf8 = ln.utf8();
					msg.payload.assign(utf8.get_data(), static_cast<size_t>(utf8.length()));
					if (!process_raw_message(msg)) {
						all_ok = false;
					}
				}
			}
			exit_code = all_ok ? 0 : 1;
			OS::get_singleton()->set_exit_code(exit_code);
		}
		return true;
	}

	// MODE_STDIO or MODE_SOCKET: wait up to 5ms for incoming requests and execute all queued messages on main thread.
	std::deque<IncomingMessage> batch;
	{
		std::unique_lock<std::mutex> lock(queue_mutex);
		if (incoming_queue.empty() && !stop_requested.load() && !(mode == MODE_STDIO && stdin_eof.load())) {
			queue_cv.wait_for(lock, std::chrono::milliseconds(5));
		}
		batch.swap(incoming_queue);
	}

	for (const IncomingMessage &msg : batch) {
		process_raw_message(msg);
		if (msg.done_promise) {
			msg.done_promise->set_value();
		}
	}

	if (stop_requested.load()) {
		return true;
	}
	if (mode == MODE_STDIO && stdin_eof.load()) {
		std::lock_guard<std::mutex> lock(queue_mutex);
		if (incoming_queue.empty()) {
			return true;
		}
	}

	return false;
}

void AuthoringDaemon::shutdown() {
	stop_requested.store(true);
	queue_cv.notify_all();

	if (listen_socket >= 0) {
		close_native_socket(listen_socket);
		listen_socket = -1;
	}

	if (io_thread.joinable()) {
		if (mode == MODE_STDIO && !stdin_eof.load()) {
			// stdin reader may be blocked in fgetc() when shutdown was triggered internally.
			io_thread.detach();
		} else {
			io_thread.join();
		}
	}

	remove_discovery_file();
	session.reset();
	initialized = false;
}
