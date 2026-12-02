/**************************************************************************/
/*  stdout_isolation.h                                                    */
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

#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Early OS-level stdout isolation for agent-native stdio protocols.
//
// Call AuthoringStdoutIsolation::init_early(argc, argv) at the earliest entry point
// (before OS_Windows / WindowsTerminalLogger / Main::setup). When stdio protocol
// flags are present (--daemon, --daemon-stdio, --exec, --exec-file, --authoring-stdio,
// --authoring-daemon), the original OS stdout handle/fd is duplicated into a private,
// non-inheritable protocol channel and OS fd 1 / STD_OUTPUT_HANDLE are redirected to
// stderr so no engine logs, driver messages, or thirdparty printf() calls can corrupt
// framed protocol output.
class AuthoringStdoutIsolation {
public:
	struct CapturedLogEntry {
		uint64_t seq = 0;
		bool is_error = false;
		std::string message;
	};

	// Scans argv for protocol stdio flags and activates OS-level stdout isolation.
	// Safe to call before Godot OS/Memory initialization; idempotent.
	static void init_early(int p_argc, char **p_argv);

	// Explicitly activates OS-level stdout isolation regardless of argv. Idempotent.
	static void activate();

	// Returns true once stdout isolation has been activated.
	static bool is_isolated();

	// Writes raw protocol bytes directly to the isolated protocol stdout handle/fd
	// (or normal stdout if isolation is not active). Thread-safe.
	static void write_protocol_bytes(const char *p_data, size_t p_len);

	// Flushes the isolated protocol output channel. Thread-safe.
	static void flush_protocol();

	// Thread-safe bounded ring buffer capture for structured diagnostics.
	static void capture_log(const char *p_text, size_t p_len, bool p_is_error);
	static void capture_log_formatted(const char *p_format, va_list p_list, bool p_is_error);
	static std::vector<CapturedLogEntry> drain_captured_logs(uint64_t p_after_seq = 0);
	static std::vector<CapturedLogEntry> peek_captured_logs(uint64_t p_after_seq = 0);
	static void clear_captured_logs();
	static uint64_t get_last_log_seq();
};
