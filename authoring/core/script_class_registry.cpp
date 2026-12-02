/**************************************************************************/
/*  script_class_registry.cpp                                             */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "script_class_registry.h"

#include "core/config/project_settings.h"
#include "core/io/resource_loader.h"
#include "core/object/class_db.h"
#include "scene/property_utils.h"

void ScriptClassRegistry::create() {
	if (!singleton) {
		singleton = memnew(ScriptClassRegistry);
	}
}

void ScriptClassRegistry::free() {
	if (singleton) {
		memdelete(singleton);
		singleton = nullptr;
	}
}

bool ScriptClassRegistry::script_class_is_parent(const String &p_class, const String &p_inherits) const {
	if (!ScriptServer::is_global_class(p_class)) {
		return false;
	}

	String base = p_class;
	while (base != p_inherits) {
		if (ClassDB::class_exists(base)) {
			return ClassDB::is_parent_class(base, p_inherits);
		} else if (ScriptServer::is_global_class(base)) {
			base = ScriptServer::get_global_class_base(base);
		} else {
			return false;
		}
	}
	return true;
}

Variant ScriptClassRegistry::script_class_instance(const String &p_class) const {
	if (ScriptServer::is_global_class(p_class)) {
		Ref<Script> script = script_class_load_script(p_class);
		if (script.is_valid()) {
			Variant v = ClassDB::instantiate(script->get_instance_base_type());
			if (v) {
				Object *obj = v;
				PropertyUtils::assign_custom_type_script(obj, script);
				obj->set_script(script);
			}
			return v;
		}
	}
	return Variant();
}

Ref<Script> ScriptClassRegistry::script_class_load_script(const String &p_class) const {
	if (!ScriptServer::is_global_class(p_class)) {
		return Ref<Script>();
	}

	String path = ScriptServer::get_global_class_path(p_class);
	return ResourceLoader::load(path, "Script");
}

void ScriptClassRegistry::script_class_set_icon_path(const String &p_class, const String &p_icon_path) {
	_script_class_icon_paths[p_class] = p_icon_path;
}

String ScriptClassRegistry::script_class_get_icon_path(const String &p_class, bool *r_valid) const {
	String current = p_class;
	while (true) {
		if (!ScriptServer::is_global_class(current)) {
			if (r_valid) {
				*r_valid = ClassDB::class_exists(current);
			}
			return String();
		}
		HashMap<StringName, String>::ConstIterator E = _script_class_icon_paths.find(current);
		if ((bool)E) {
			if (r_valid) {
				*r_valid = !E->value.is_empty();
				return E->value;
			} else if (!E->value.is_empty()) {
				return E->value;
			}
		}
		current = ScriptServer::get_global_class_base(current);
	}
}

StringName ScriptClassRegistry::script_class_get_name(const String &p_path) const {
	return _script_class_file_to_path.has(p_path) ? _script_class_file_to_path[p_path] : StringName();
}

void ScriptClassRegistry::script_class_set_name(const String &p_path, const StringName &p_class) {
	_script_class_file_to_path[p_path] = p_class;
}

void ScriptClassRegistry::script_class_save_global_classes() {
	LocalVector<StringName> global_classes;
	ScriptServer::get_global_class_list(global_classes);
	Array array_classes;
	for (const StringName &class_name : global_classes) {
		Dictionary d;
		String *icon = _script_class_icon_paths.getptr(class_name);
		d["class"] = class_name;
		d["language"] = ScriptServer::get_global_class_language(class_name);
		d["path"] = ScriptServer::get_global_class_path(class_name);
		d["base"] = ScriptServer::get_global_class_base(class_name);
		d["icon"] = icon ? *icon : String();
		d["is_abstract"] = ScriptServer::is_global_class_abstract(class_name);
		d["is_tool"] = ScriptServer::is_global_class_tool(class_name);
		array_classes.push_back(d);
	}
	ProjectSettings::get_singleton()->store_global_class_list(array_classes);
}

void ScriptClassRegistry::script_class_load_icon_paths() {
	script_class_clear_icon_paths();

#ifndef DISABLE_DEPRECATED
	if (ProjectSettings::get_singleton()->has_setting("_global_script_class_icons")) {
		Dictionary d = GLOBAL_GET("_global_script_class_icons");

		for (const KeyValue<Variant, Variant> &kv : d) {
			String name = kv.key.operator String();
			_script_class_icon_paths[name] = kv.value;

			String path = ScriptServer::get_global_class_path(name);
			script_class_set_name(path, name);
		}
		ProjectSettings::get_singleton()->clear("_global_script_class_icons");
	}
#endif

	Array script_classes = ProjectSettings::get_singleton()->get_global_class_list();
	for (int i = 0; i < script_classes.size(); i++) {
		Dictionary d = script_classes[i];
		if (!d.has("class") || !d.has("path") || !d.has("icon")) {
			continue;
		}

		String name = d["class"];
		_script_class_icon_paths[name] = d["icon"];
		script_class_set_name(d["path"], name);
	}
}
