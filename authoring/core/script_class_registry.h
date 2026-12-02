/**************************************************************************/
/*  script_class_registry.h                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/object/script_language.h"
#include "core/string/string_name.h"
#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/variant/variant.h"

class ScriptClassRegistry {
	static inline ScriptClassRegistry *singleton = nullptr;

	HashMap<StringName, String> _script_class_icon_paths;
	HashMap<String, StringName> _script_class_file_to_path;

public:
	static ScriptClassRegistry *get_singleton() { return singleton; }
	static void create();
	static void free();

	bool script_class_is_parent(const String &p_class, const String &p_inherits) const;
	Variant script_class_instance(const String &p_class) const;
	Ref<Script> script_class_load_script(const String &p_class) const;

	StringName script_class_get_name(const String &p_path) const;
	void script_class_set_name(const String &p_path, const StringName &p_class);

	String script_class_get_icon_path(const String &p_class, bool *r_valid = nullptr) const;
	void script_class_set_icon_path(const String &p_class, const String &p_icon_path);
	void script_class_clear_icon_paths() { _script_class_icon_paths.clear(); }

	void script_class_save_global_classes();
	void script_class_load_icon_paths();
};
