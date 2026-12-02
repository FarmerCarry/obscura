/**************************************************************************/
/*  authoring_host.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring_host.h"

#include "core/string/print_string.h"
#include "core/variant/variant.h"

void AuthoringHost::add_init_callback(InitCallback p_callback) {
	if (!p_callback) {
		return;
	}
	if (init_callbacks_ran) {
		p_callback();
		return;
	}
	init_callbacks.push_back(p_callback);
}

void AuthoringHost::run_init_callbacks() {
	if (init_callbacks_ran) {
		return;
	}
	init_callbacks_ran = true;
	Vector<InitCallback> callbacks = init_callbacks;
	for (int i = 0; i < callbacks.size(); i++) {
		if (callbacks[i]) {
			callbacks[i]();
		}
	}
}

void AuthoringHost::cleanup() {
	init_callbacks.clear();
	init_callbacks_ran = false;
	clear_io_errors();
	clear_warnings();
}

void AuthoringHost::add_io_error(const String &p_error) {
	{
		MutexLock lock(diag_mutex);
		io_errors.push_back(p_error);
	}
	print_error(p_error);
}

Vector<String> AuthoringHost::get_io_errors() {
	MutexLock lock(diag_mutex);
	return io_errors;
}

void AuthoringHost::clear_io_errors() {
	MutexLock lock(diag_mutex);
	io_errors.clear();
}

void AuthoringHost::add_warning(const String &p_warning) {
	{
		MutexLock lock(diag_mutex);
		warnings.push_back(p_warning);
	}
	print_verbose("AuthoringHost warning: " + p_warning);
}

Vector<String> AuthoringHost::get_warnings() {
	MutexLock lock(diag_mutex);
	return warnings;
}

void AuthoringHost::clear_warnings() {
	MutexLock lock(diag_mutex);
	warnings.clear();
}
