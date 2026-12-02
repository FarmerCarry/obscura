/**************************************************************************/
/*  authoring_host.h                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/os/mutex.h"
#include "core/string/ustring.h"
#include "core/templates/vector.h"

class AuthoringHost {
public:
	typedef void (*InitCallback)();

	enum SceneNameCasing {
		SCENE_NAME_CASING_AUTO,
		SCENE_NAME_CASING_PASCAL_CASE,
		SCENE_NAME_CASING_SNAKE_CASE,
		SCENE_NAME_CASING_KEBAB_CASE,
		SCENE_NAME_CASING_CAMEL_CASE,
	};

private:
	static inline Vector<InitCallback> init_callbacks;
	static inline bool init_callbacks_ran = false;
	static inline bool exiting = false;

	static inline Mutex diag_mutex;
	static inline Vector<String> io_errors;
	static inline Vector<String> warnings;

public:
	static void add_init_callback(InitCallback p_callback);
	static void run_init_callbacks();
	static bool has_run_init_callbacks() { return init_callbacks_ran; }
	static void cleanup();

	static void set_exiting(bool p_exiting) { exiting = p_exiting; }
	static bool is_exiting() { return exiting; }

	static void add_io_error(const String &p_error);
	static Vector<String> get_io_errors();
	static void clear_io_errors();

	static void add_warning(const String &p_warning);
	static Vector<String> get_warnings();
	static void clear_warnings();

	static float get_scale() { return 1.0f; }
};

struct AuthoringProgress {
	String task;
	String label;
	int amount = 0;

	bool step(const String &p_state, int p_step = -1, bool p_force_refresh = true) {
		return false;
	}

	AuthoringProgress(const String &p_task, const String &p_label, int p_amount, bool p_can_cancel = false, bool p_force_background = false) :
			task(p_task), label(p_label), amount(p_amount) {}
	~AuthoringProgress() = default;
};

struct AuthoringProgressBG {
	String task;
	String label;
	int amount = 0;

	void step(int p_step = -1) {}

	AuthoringProgressBG(const String &p_task, const String &p_label, int p_amount) :
			task(p_task), label(p_label), amount(p_amount) {}
	~AuthoringProgressBG() = default;
};
