extends SceneTree

static func _sanitize_prop(p: Dictionary) -> Dictionary:
	return {
		"name": String(p.get("name", "")),
		"type": int(p.get("type", 0)),
		"class_name": String(p.get("class_name", "")),
		"hint": int(p.get("hint", 0)),
		"hint_string": String(p.get("hint_string", "")),
		"usage": int(p.get("usage", 0)),
	}

static func resolve_out_path() -> String:
	var out_path := ""
	var user_args := OS.get_cmdline_user_args()
	for i in range(user_args.size()):
		if user_args[i] == "--out" and i + 1 < user_args.size():
			out_path = user_args[i + 1]
	if out_path.is_empty():
		out_path = OS.get_environment("GODOT_CLASSDB_OUT")
	if out_path.is_empty():
		out_path = ProjectSettings.globalize_path("res://.agents/upstream_runtime_classdb.json")
	return out_path

static func dump_to_file(out_path: String) -> int:
	var out_dir := out_path.get_base_dir()
	if not out_dir.is_empty():
		DirAccess.make_dir_recursive_absolute(out_dir)

	var raw_classes := Array(ClassDB.get_class_list())
	raw_classes.sort()

	var classes_dict := {}
	for cls_var in raw_classes:
		var cls_name := String(cls_var)
		var cls_sn := StringName(cls_name)

		var props := []
		for p in ClassDB.class_get_property_list(cls_sn, true):
			props.append(_sanitize_prop(p))

		var methods := []
		for m in ClassDB.class_get_method_list(cls_sn, true):
			var ret: Dictionary = m.get("return", {})
			var m_args := []
			for a in m.get("args", []):
				m_args.append(_sanitize_prop(a))
			methods.append({
				"name": String(m.get("name", "")),
				"return_type": int(ret.get("type", 0)),
				"return_class_name": String(ret.get("class_name", "")),
				"return_hint": int(ret.get("hint", 0)),
				"return_hint_string": String(ret.get("hint_string", "")),
				"return_usage": int(ret.get("usage", 0)),
				"args": m_args,
				"default_args_count": m.get("default_args", []).size(),
				"flags": int(m.get("flags", 0)),
			})

		var signals := []
		for s in ClassDB.class_get_signal_list(cls_sn, true):
			var s_args := []
			for a in s.get("args", []):
				s_args.append(_sanitize_prop(a))
			signals.append({
				"name": String(s.get("name", "")),
				"args": s_args,
			})

		var constants := {}
		var const_list := Array(ClassDB.class_get_integer_constant_list(cls_sn, true))
		const_list.sort()
		for c_var in const_list:
			var c_name := String(c_var)
			var c_sn := StringName(c_name)
			constants[c_name] = {
				"value": int(ClassDB.class_get_integer_constant(cls_sn, c_sn)),
				"enum": String(ClassDB.class_get_integer_constant_enum(cls_sn, c_sn, true)),
			}

		var enums := {}
		var enum_list := Array(ClassDB.class_get_enum_list(cls_sn, true))
		enum_list.sort()
		for e_var in enum_list:
			var e_name := String(e_var)
			var e_sn := StringName(e_name)
			var e_vals := {}
			var e_consts := Array(ClassDB.class_get_enum_constants(cls_sn, e_sn, true))
			for ec_var in e_consts:
				var ec_name := String(ec_var)
				e_vals[ec_name] = int(ClassDB.class_get_integer_constant(cls_sn, StringName(ec_name)))
			enums[e_name] = {
				"is_bitfield": bool(ClassDB.is_class_enum_bitfield(cls_sn, e_sn, true)),
				"values": e_vals,
			}

		classes_dict[cls_name] = {
			"name": cls_name,
			"parent_class": String(ClassDB.get_parent_class(cls_sn)),
			"is_instantiable": bool(ClassDB.can_instantiate(cls_sn)),
			"is_exposed": bool(ClassDB.is_class_exposed(cls_sn)),
			"is_enabled": bool(ClassDB.is_class_enabled(cls_sn)),
			"api_type": int(ClassDB.class_get_api_type(cls_sn)),
			"properties": props,
			"methods": methods,
			"signals": signals,
			"constants": constants,
			"enums": enums,
		}

	var payload := {
		"engine_version": Engine.get_version_info(),
		"class_count": raw_classes.size(),
		"classes": classes_dict,
	}

	var f := FileAccess.open(out_path, FileAccess.WRITE)
	if f == null:
		push_error("Failed to open output file: %s (err=%d)" % [out_path, FileAccess.get_open_error()])
		return 1

	f.store_string(JSON.stringify(payload, "\t", false))
	f.close()
	print("Dumped %d ClassDB classes to %s" % [raw_classes.size(), out_path])
	return 0

func _initialize() -> void:
	var rc := dump_to_file(resolve_out_path())
	quit(rc)
