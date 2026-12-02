/**************************************************************************/
/*  stdout_isolation.cpp                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "stdout_isolation.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>

#if defined(WINDOWS_ENABLED) || defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {

constexpr size_t MAX_CAPTURED_LOG_ENTRIES = 2048;

std::atomic<bool> g_isolated{ false };
std::mutex g_protocol_mutex;
std::mutex g_log_mutex;
std::deque<AuthoringStdoutIsolation::CapturedLogEntry> g_log_ring;
uint64_t g_log_seq = 0;

#if defined(WINDOWS_ENABLED) || defined(_WIN32)
HANDLE g_protocol_handle = INVALID_HANDLE_VALUE;
int g_protocol_fd = -1;
#else
int g_protocol_fd = -1;
#endif

bool arg_matches_flag(const char *p_arg, const char *p_flag) {
	if (!p_arg || !p_flag) {
		return false;
	}
	if (std::strcmp(p_arg, p_flag) == 0) {
		return true;
	}
	const size_t flag_len = std::strlen(p_flag);
	return std::strncmp(p_arg, p_flag, flag_len) == 0 && p_arg[flag_len] == '=';
}

bool should_isolate_for_argv(int p_argc, char **p_argv) {
	if (p_argc <= 1 || p_argv == nullptr) {
		return false;
	}
	for (int i = 1; i < p_argc; ++i) {
		const char *arg = p_argv[i];
		if (!arg) {
			continue;
		}
		// Stop scanning engine flags once user argument separator is reached.
		if (std::strcmp(arg, "--") == 0 || std::strcmp(arg, "++") == 0) {
			break;
		}
		if (arg_matches_flag(arg, "--daemon") ||
				arg_matches_flag(arg, "--daemon-stdio") ||
				arg_matches_flag(arg, "--exec") ||
				arg_matches_flag(arg, "--exec-file") ||
				arg_matches_flag(arg, "--authoring-stdio") ||
				arg_matches_flag(arg, "--authoring-daemon")) {
			return true;
		}
	}
	return false;
}

} // namespace

void AuthoringStdoutIsolation::init_early(int p_argc, char **p_argv) {
	if (g_isolated.load(std::memory_order_acquire)) {
		return;
	}
	if (should_isolate_for_argv(p_argc, p_argv)) {
		activate();
	}
}

void AuthoringStdoutIsolation::activate() {
	std::lock_guard<std::mutex> lock(g_protocol_mutex);
	if (g_isolated.load(std::memory_order_relaxed)) {
		return;
	}

	std::fflush(stdout);
	std::fflush(stderr);

#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	HANDLE orig_stdout = GetStdHandle(STD_OUTPUT_HANDLE);
	HANDLE orig_stderr = GetStdHandle(STD_ERROR_HANDLE);

	if (orig_stdout != nullptr && orig_stdout != INVALID_HANDLE_VALUE) {
		HANDLE dup_handle = INVALID_HANDLE_VALUE;
		if (DuplicateHandle(
					GetCurrentProcess(),
					orig_stdout,
					GetCurrentProcess(),
					&dup_handle,
					0,
					FALSE,
					DUPLICATE_SAME_ACCESS)) {
			g_protocol_handle = dup_handle;
		}
	}

	// Also duplicate CRT fd 1 as fallback if Win32 handle duplication was unavailable.
	if (g_protocol_handle == INVALID_HANDLE_VALUE) {
		int dup_fd = _dup(1);
		if (dup_fd >= 0) {
			_setmode(dup_fd, _O_BINARY);
			g_protocol_fd = dup_fd;
		}
	}

	// Redirect CRT stdout (fd 1) to stderr (fd 2) so printf/vprintf/fwrite(stdout)
	// cannot write to the protocol pipe.
	_dup2(2, 1);

	// Redirect Win32 STD_OUTPUT_HANDLE to STD_ERROR_HANDLE so WindowsTerminalLogger
	// and Win32 callers write to stderr instead of the protocol pipe.
	if (orig_stderr != nullptr && orig_stderr != INVALID_HANDLE_VALUE) {
		SetStdHandle(STD_OUTPUT_HANDLE, orig_stderr);
	} else {
		HANDLE nul_handle = CreateFileW(
				L"NUL",
				GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				nullptr,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL,
				nullptr);
		if (nul_handle != INVALID_HANDLE_VALUE) {
			SetStdHandle(STD_OUTPUT_HANDLE, nul_handle);
		}
	}
#else
	int dup_fd = dup(STDOUT_FILENO);
	if (dup_fd >= 0) {
		int flags = fcntl(dup_fd, F_GETFD);
		if (flags != -1) {
			fcntl(dup_fd, F_SETFD, flags | FD_CLOEXEC);
		}
		g_protocol_fd = dup_fd;
	}
	dup2(STDERR_FILENO, STDOUT_FILENO);
#endif

	g_isolated.store(true, std::memory_order_release);
}

bool AuthoringStdoutIsolation::is_isolated() {
	return g_isolated.load(std::memory_order_acquire);
}

void AuthoringStdoutIsolation::write_protocol_bytes(const char *p_data, size_t p_len) {
	if (p_data == nullptr || p_len == 0) {
		return;
	}

	std::lock_guard<std::mutex> lock(g_protocol_mutex);

	if (!g_isolated.load(std::memory_order_relaxed)) {
		std::fwrite(p_data, 1, p_len, stdout);
		return;
	}

#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	if (g_protocol_handle != INVALID_HANDLE_VALUE) {
		size_t offset = 0;
		while (offset < p_len) {
			DWORD chunk = (p_len - offset > 0x7fffffffULL) ? 0x7fffffffU : static_cast<DWORD>(p_len - offset);
			DWORD written = 0;
			if (!WriteFile(g_protocol_handle, p_data + offset, chunk, &written, nullptr) || written == 0) {
				break;
			}
			offset += static_cast<size_t>(written);
		}
		return;
	}
	if (g_protocol_fd >= 0) {
		size_t offset = 0;
		while (offset < p_len) {
			unsigned int chunk = (p_len - offset > 0x7fffffffULL) ? 0x7fffffffU : static_cast<unsigned int>(p_len - offset);
			int written = _write(g_protocol_fd, p_data + offset, chunk);
			if (written <= 0) {
				break;
			}
			offset += static_cast<size_t>(written);
		}
	}
#else
	if (g_protocol_fd >= 0) {
		size_t offset = 0;
		while (offset < p_len) {
			ssize_t written = write(g_protocol_fd, p_data + offset, p_len - offset);
			if (written < 0) {
				if (errno == EINTR) {
					continue;
				}
				break;
			}
			if (written == 0) {
				break;
			}
			offset += static_cast<size_t>(written);
		}
	}
#endif
}

void AuthoringStdoutIsolation::flush_protocol() {
	std::lock_guard<std::mutex> lock(g_protocol_mutex);

	if (!g_isolated.load(std::memory_order_relaxed)) {
		std::fflush(stdout);
		return;
	}

#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	if (g_protocol_handle != INVALID_HANDLE_VALUE) {
		// FlushFileBuffers is a no-op / ERROR_INVALID_FUNCTION on some pipe/console handles; ignore failure.
		FlushFileBuffers(g_protocol_handle);
	}
#endif
}

void AuthoringStdoutIsolation::capture_log(const char *p_text, size_t p_len, bool p_is_error) {
	if (p_text == nullptr || p_len == 0) {
		return;
	}

	std::lock_guard<std::mutex> lock(g_log_mutex);
	CapturedLogEntry entry;
	entry.seq = ++g_log_seq;
	entry.is_error = p_is_error;
	entry.message.assign(p_text, p_len);

	if (g_log_ring.size() >= MAX_CAPTURED_LOG_ENTRIES) {
		g_log_ring.pop_front();
	}
	g_log_ring.push_back(std::move(entry));
}

void AuthoringStdoutIsolation::capture_log_formatted(const char *p_format, va_list p_list, bool p_is_error) {
	if (p_format == nullptr) {
		return;
	}

	char stack_buf[1024];
	va_list list_copy;
	va_copy(list_copy, p_list);
	int needed = std::vsnprintf(stack_buf, sizeof(stack_buf), p_format, p_list);
	if (needed < 0) {
		va_end(list_copy);
		return;
	}
	if (static_cast<size_t>(needed) < sizeof(stack_buf)) {
		va_end(list_copy);
		capture_log(stack_buf, static_cast<size_t>(needed), p_is_error);
		return;
	}

	std::string dyn_buf(static_cast<size_t>(needed) + 1, '\0');
	int written = std::vsnprintf(dyn_buf.data(), dyn_buf.size(), p_format, list_copy);
	va_end(list_copy);
	if (written > 0) {
		capture_log(dyn_buf.data(), static_cast<size_t>(written), p_is_error);
	}
}

std::vector<AuthoringStdoutIsolation::CapturedLogEntry> AuthoringStdoutIsolation::drain_captured_logs(uint64_t p_after_seq) {
	std::lock_guard<std::mutex> lock(g_log_mutex);
	std::vector<CapturedLogEntry> out;
	out.reserve(g_log_ring.size());
	for (const CapturedLogEntry &entry : g_log_ring) {
		if (entry.seq > p_after_seq) {
			out.push_back(entry);
		}
	}
	g_log_ring.clear();
	return out;
}

std::vector<AuthoringStdoutIsolation::CapturedLogEntry> AuthoringStdoutIsolation::peek_captured_logs(uint64_t p_after_seq) {
	std::lock_guard<std::mutex> lock(g_log_mutex);
	std::vector<CapturedLogEntry> out;
	for (const CapturedLogEntry &entry : g_log_ring) {
		if (entry.seq > p_after_seq) {
			out.push_back(entry);
		}
	}
	return out;
}

void AuthoringStdoutIsolation::clear_captured_logs() {
	std::lock_guard<std::mutex> lock(g_log_mutex);
	g_log_ring.clear();
}

uint64_t AuthoringStdoutIsolation::get_last_log_seq() {
	std::lock_guard<std::mutex> lock(g_log_mutex);
	return g_log_seq;
}
