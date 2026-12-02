/**************************************************************************/
/*  protocol_schema.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "protocol_schema.h"

#include "authoring/core/authoring_session.h"

#include "core/config/engine.h"
#include "core/io/json.h"
#include "core/io/resource.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_uid.h"
#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "core/version.h"
#include "servers/rendering/rendering_server.h"

static bool is_json_integer(const Variant &p_val, int64_t &r_out) {
	if (p_val.get_type() == Variant::INT) {
		r_out = int64_t(p_val);
		return true;
	}
	if (p_val.get_type() == Variant::FLOAT) {
		double d = double(p_val);
		if (Math::is_finite(d) && Math::floor(d) == d && d >= -9007199254740992.0 && d <= 9007199254740992.0) {
			r_out = int64_t(d);
			return true;
		}
	}
	return false;
}

static bool is_json_number(const Variant &p_val, double &r_out) {
	if (p_val.get_type() == Variant::INT) {
		r_out = double(int64_t(p_val));
		return true;
	}
	if (p_val.get_type() == Variant::FLOAT) {
		double d = double(p_val);
		if (Math::is_finite(d)) {
			r_out = d;
			return true;
		}
	}
	return false;
}

static bool extract_double_array(const Variant &p_val, int p_expected_len, Vector<double> &r_out) {
	if (p_val.get_type() != Variant::ARRAY) {
		return false;
	}
	Array arr = p_val;
	if (p_expected_len >= 0 && arr.size() != p_expected_len) {
		return false;
	}
	r_out.resize(arr.size());
	for (int i = 0; i < arr.size(); i++) {
		double d = 0.0;
		if (!is_json_number(arr[i], d)) {
			return false;
		}
		r_out.write[i] = d;
	}
	return true;
}

static bool extract_int_array(const Variant &p_val, int p_expected_len, Vector<int64_t> &r_out) {
	if (p_val.get_type() != Variant::ARRAY) {
		return false;
	}
	Array arr = p_val;
	if (p_expected_len >= 0 && arr.size() != p_expected_len) {
		return false;
	}
	r_out.resize(arr.size());
	for (int i = 0; i < arr.size(); i++) {
		int64_t v = 0;
		if (!is_json_integer(arr[i], v)) {
			return false;
		}
		r_out.write[i] = v;
	}
	return true;
}

Dictionary DaemonResponse::to_dict() const {
	Dictionary d;
	d["id"] = id;
	d["ok"] = ok;
	d["results"] = results;

	Array diag_arr;
	for (int i = 0; i < diagnostics.size(); i++) {
		diag_arr.push_back(diagnostics[i].to_dict());
	}
	d["diagnostics"] = diag_arr;

	if (!artifacts.is_empty()) {
		Array art_arr;
		for (int i = 0; i < artifacts.size(); i++) {
			art_arr.push_back(artifacts[i].to_dict());
		}
		d["artifacts"] = art_arr;
	}
	return d;
}

String DaemonResponse::to_json() const {
	return JSON::stringify(to_dict(), "", false, true);
}

Dictionary DaemonResponse::to_jsonrpc_dict(const Variant &p_raw_id) const {
	Dictionary env;
	env["jsonrpc"] = "2.0";
	if (p_raw_id.get_type() != Variant::NIL) {
		env["id"] = p_raw_id;
	} else {
		env["id"] = id;
	}
	env["result"] = to_dict();
	return env;
}

String DaemonResponse::to_jsonrpc_json(const Variant &p_raw_id) const {
	return JSON::stringify(to_jsonrpc_dict(p_raw_id), "", false, true);
}

Error ProtocolSchema::parse_request(const String &p_json_line, DaemonRequest &r_req, AuthoringDiagnostic &r_err) {
	r_req = DaemonRequest();
	r_err = AuthoringDiagnostic();

	Ref<JSON> json;
	json.instantiate();
	Error parse_err = json->parse(p_json_line);
	if (parse_err != OK) {
		r_err.op_index = -1;
		r_err.code = "PARSE_ERROR";
		r_err.target = "request";
		r_err.message = vformat("Invalid JSON at line %d: %s", json->get_error_line(), json->get_error_message());
		return ERR_PARSE_ERROR;
	}

	Variant data = json->get_data();
	if (data.get_type() != Variant::DICTIONARY) {
		r_err.op_index = -1;
		r_err.code = "INVALID_REQUEST";
		r_err.target = "request";
		r_err.message = "Request payload must be a JSON object.";
		return ERR_INVALID_DATA;
	}

	Dictionary root = data;

	// JSON-RPC 2.0 envelope normalization.
	if (root.has("jsonrpc") && String(root["jsonrpc"]) == "2.0") {
		r_req.is_jsonrpc = true;
		r_req.raw_id = root.get("id", Variant());
		if (r_req.raw_id.get_type() == Variant::INT || r_req.raw_id.get_type() == Variant::FLOAT) {
			r_req.has_jsonrpc_numeric_id = true;
			int64_t iv = 0;
			if (is_json_integer(r_req.raw_id, iv)) {
				r_req.raw_id = iv;
				r_req.id = itos(iv);
			} else {
				r_req.id = String(r_req.raw_id);
			}
		} else if (r_req.raw_id.get_type() == Variant::STRING) {
			r_req.id = String(r_req.raw_id);
		} else {
			r_req.id = "";
		}

		if (!root.has("method") || root["method"].get_type() != Variant::STRING) {
			r_err.op_index = -1;
			r_err.code = "INVALID_REQUEST";
			r_err.target = "method";
			r_err.message = "JSON-RPC 2.0 request missing string 'method'.";
			return ERR_INVALID_DATA;
		}

		String method = root["method"];
		Variant params_v = root.get("params", Dictionary());
		Dictionary params;
		if (params_v.get_type() == Variant::DICTIONARY) {
			params = params_v;
		} else if (params_v.get_type() != Variant::NIL) {
			r_err.op_index = -1;
			r_err.code = "INVALID_REQUEST";
			r_err.target = "params";
			r_err.message = "JSON-RPC 2.0 'params' must be an object.";
			return ERR_INVALID_DATA;
		}

		if (method == "daemon.execute") {
			r_req.atomic = params.has("atomic") ? bool(params["atomic"]) : true;
			if (!params.has("ops") || params["ops"].get_type() != Variant::ARRAY) {
				r_err.op_index = -1;
				r_err.code = "INVALID_REQUEST";
				r_err.target = "params.ops";
				r_err.message = "daemon.execute requires 'params.ops' array.";
				return ERR_INVALID_DATA;
			}
			Array ops = params["ops"];
			for (int i = 0; i < ops.size(); i++) {
				if (ops[i].get_type() != Variant::DICTIONARY) {
					r_err.op_index = i;
					r_err.code = "INVALID_REQUEST";
					r_err.target = vformat("ops[%d]", i);
					r_err.message = "Each op must be an object with 'cmd' and 'args'.";
					return ERR_INVALID_DATA;
				}
				Dictionary op_d = ops[i];
				if (!op_d.has("cmd") || op_d["cmd"].get_type() != Variant::STRING) {
					r_err.op_index = i;
					r_err.code = "INVALID_REQUEST";
					r_err.target = vformat("ops[%d].cmd", i);
					r_err.message = "Each op requires string 'cmd'.";
					return ERR_INVALID_DATA;
				}
				DaemonOp op;
				op.cmd = op_d["cmd"];
				Variant a = op_d.get("args", Dictionary());
				if (a.get_type() == Variant::DICTIONARY) {
					op.args = a;
				} else if (a.get_type() != Variant::NIL) {
					r_err.op_index = i;
					r_err.code = "INVALID_ARGS";
					r_err.target = op.cmd;
					r_err.message = "Op 'args' must be a JSON object.";
					return ERR_INVALID_DATA;
				}
				r_req.ops.push_back(op);
			}
			return OK;
		}

		// Single-command JSON-RPC 2.0 shorthand: method == "<cmd>".
		r_req.atomic = true;
		DaemonOp op;
		op.cmd = method;
		op.args = params;
		r_req.ops.push_back(op);
		return OK;
	}

	// Native DaemonRequest envelope: { id, atomic?, ops: [{ cmd, args }] }.
	if (root.has("id")) {
		Variant id_v = root["id"];
		int64_t iv = 0;
		if (is_json_integer(id_v, iv)) {
			r_req.id = itos(iv);
		} else {
			r_req.id = String(id_v);
		}
	}

	if (root.has("atomic")) {
		if (root["atomic"].get_type() != Variant::BOOL) {
			r_err.op_index = -1;
			r_err.code = "INVALID_REQUEST";
			r_err.target = "atomic";
			r_err.message = "'atomic' must be a boolean.";
			return ERR_INVALID_DATA;
		}
		r_req.atomic = bool(root["atomic"]);
	} else {
		r_req.atomic = true;
	}

	// Convenience: also allow top-level single op shorthand { id, cmd, args } if ops missing.
	if (!root.has("ops") && root.has("cmd") && root["cmd"].get_type() == Variant::STRING) {
		DaemonOp op;
		op.cmd = root["cmd"];
		Variant a = root.get("args", Dictionary());
		if (a.get_type() == Variant::DICTIONARY) {
			op.args = a;
		}
		r_req.ops.push_back(op);
		return OK;
	}

	if (!root.has("ops") || root["ops"].get_type() != Variant::ARRAY) {
		r_err.op_index = -1;
		r_err.code = "INVALID_REQUEST";
		r_err.target = "ops";
		r_err.message = "Request requires an 'ops' array of {cmd, args} objects.";
		return ERR_INVALID_DATA;
	}

	Array ops = root["ops"];
	for (int i = 0; i < ops.size(); i++) {
		if (ops[i].get_type() != Variant::DICTIONARY) {
			r_err.op_index = i;
			r_err.code = "INVALID_REQUEST";
			r_err.target = vformat("ops[%d]", i);
			r_err.message = "Each element in 'ops' must be an object.";
			return ERR_INVALID_DATA;
		}
		Dictionary op_d = ops[i];
		if (!op_d.has("cmd") || op_d["cmd"].get_type() != Variant::STRING || String(op_d["cmd"]).is_empty()) {
			r_err.op_index = i;
			r_err.code = "INVALID_REQUEST";
			r_err.target = vformat("ops[%d].cmd", i);
			r_err.message = "Each op requires a non-empty string 'cmd'.";
			return ERR_INVALID_DATA;
		}
		DaemonOp op;
		op.cmd = op_d["cmd"];
		Variant a = op_d.get("args", Dictionary());
		if (a.get_type() == Variant::DICTIONARY) {
			op.args = a;
		} else if (a.get_type() != Variant::NIL) {
			r_err.op_index = i;
			r_err.code = "INVALID_ARGS";
			r_err.target = op.cmd;
			r_err.message = "Op 'args' must be a JSON object.";
			return ERR_INVALID_DATA;
		}
		r_req.ops.push_back(op);
	}

	return OK;
}

static bool check_json_schema_value(const Dictionary &p_schema, const Variant &p_val, String &r_reason) {
	if (p_schema.is_empty()) {
		return true;
	}
	if (p_schema.has("enum")) {
		Array allowed = p_schema["enum"];
		bool matched = false;
		for (int i = 0; i < allowed.size(); i++) {
			if (allowed[i] == p_val) {
				matched = true;
				break;
			}
			int64_t a_int = 0, v_int = 0;
			if (is_json_integer(allowed[i], a_int) && is_json_integer(p_val, v_int) && a_int == v_int) {
				matched = true;
				break;
			}
		}
		if (!matched) {
			r_reason = "Value is not one of the allowed enum values.";
			return false;
		}
	}
	if (!p_schema.has("type")) {
		return true;
	}
	String t = p_schema["type"];
	if (t == "string") {
		if (p_val.get_type() != Variant::STRING) {
			r_reason = "Expected string.";
			return false;
		}
	} else if (t == "boolean") {
		if (p_val.get_type() != Variant::BOOL) {
			r_reason = "Expected boolean.";
			return false;
		}
	} else if (t == "integer") {
		int64_t iv = 0;
		if (!is_json_integer(p_val, iv)) {
			r_reason = "Expected integer.";
			return false;
		}
	} else if (t == "number") {
		double dv = 0.0;
		if (!is_json_number(p_val, dv)) {
			r_reason = "Expected number.";
			return false;
		}
	} else if (t == "array") {
		if (p_val.get_type() != Variant::ARRAY) {
			r_reason = "Expected array.";
			return false;
		}
	} else if (t == "object") {
		if (p_val.get_type() != Variant::DICTIONARY) {
			r_reason = "Expected object.";
			return false;
		}
	}
	return true;
}

bool ProtocolSchema::validate_args(const AuthoringCommandSpec &p_spec, const Dictionary &p_args, AuthoringDiagnostic &r_err) {
	if (p_spec.args_schema.is_empty()) {
		return true;
	}
	Dictionary props = p_spec.args_schema.get("properties", Dictionary());

	if (p_spec.args_schema.has("required")) {
		Array req = p_spec.args_schema["required"];
		for (int i = 0; i < req.size(); i++) {
			String key = req[i];
			if (!p_args.has(key) || p_args[key].get_type() == Variant::NIL) {
				r_err.code = "INVALID_ARGS";
				r_err.target = vformat("%s.%s", p_spec.cmd, key);
				r_err.message = vformat("Missing required argument '%s' for command '%s'.", key, p_spec.cmd);
				r_err.expected_schema = props.has(key) ? Dictionary(props[key]) : p_spec.args_schema;
				return false;
			}
		}
	}

	Array keys = p_args.keys();
	for (int i = 0; i < keys.size(); i++) {
		String key = keys[i];
		if (!props.has(key)) {
			if (p_spec.args_schema.has("additionalProperties") && !bool(p_spec.args_schema["additionalProperties"])) {
				r_err.code = "INVALID_ARGS";
				r_err.target = vformat("%s.%s", p_spec.cmd, key);
				r_err.message = vformat("Unknown argument '%s' for command '%s'.", key, p_spec.cmd);
				r_err.expected_schema = p_spec.args_schema;
				return false;
			}
			continue;
		}
		Variant prop_schema_v = props[key];
		if (prop_schema_v.get_type() != Variant::DICTIONARY) {
			continue;
		}
		Dictionary prop_schema = prop_schema_v;
		Variant val = p_args[key];
		if (val.get_type() == Variant::NIL) {
			continue;
		}
		String reason;
		if (!check_json_schema_value(prop_schema, val, reason)) {
			r_err.code = "INVALID_ARGS";
			r_err.target = vformat("%s.%s", p_spec.cmd, key);
			r_err.message = vformat("Invalid argument '%s' for '%s': %s", key, p_spec.cmd, reason);
			r_err.expected_schema = prop_schema;
			return false;
		}
	}

	return true;
}

Array ProtocolSchema::get_diagnostic_codes() {
	Array codes;
	const char *list[] = {
		"PARSE_ERROR",
		"INVALID_REQUEST",
		"UNKNOWN_COMMAND",
		"INVALID_ARGS",
		"UNKNOWN_CLASS",
		"UNKNOWN_PROPERTY",
		"INVALID_PROPERTY_TYPE",
		"MISSING_UID",
		"NODE_NOT_FOUND",
		"SCENE_NOT_FOUND",
		"RESOURCE_NOT_FOUND",
		"FILE_NOT_FOUND",
		"IO_ERROR",
		"GDSCRIPT_COMPILE_ERROR",
		"SHADER_COMPILE_ERROR",
		"RUNTIME_SCRIPT_ERROR",
		"ENGINE_ERROR",
		"IMPORT_FAILED",
		"EXPORT_FAILED",
		"BAKE_FAILED",
		"DEPENDENCY_BLOCKED",
		"TRANSACTION_ROLLED_BACK",
		"INTERNAL_ERROR",
	};
	for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
		codes.push_back(String(list[i]));
	}
	return codes;
}

Dictionary ProtocolSchema::export_full_schema(const Vector<AuthoringCommandSpec> &p_specs) {
	Dictionary out;
	out["schema_version"] = "1.0.0";
	out["engine_version"] = String(GODOT_VERSION_FULL_CONFIG);

	Dictionary req_env;
	req_env["type"] = "object";
	Dictionary req_props;
	req_props["id"] = AuthoringSchema::string_prop("Request correlation identifier");
	req_props["atomic"] = AuthoringSchema::boolean_prop("Roll back entire batch on first op failure (default true)");
	Dictionary op_props;
	op_props["cmd"] = AuthoringSchema::string_prop("Canonical command name (<domain>.<action>)");
	op_props["args"] = AuthoringSchema::object();
	req_props["ops"] = AuthoringSchema::array_prop(AuthoringSchema::object(op_props, AuthoringSchema::req("cmd")), "Ordered operations to execute");
	req_env["properties"] = req_props;
	req_env["required"] = AuthoringSchema::req("id", "ops");
	out["request_envelope"] = req_env;

	Dictionary resp_env;
	resp_env["type"] = "object";
	Dictionary resp_props;
	resp_props["id"] = AuthoringSchema::string_prop("Echoed request identifier");
	resp_props["ok"] = AuthoringSchema::boolean_prop("True if all operations succeeded");
	resp_props["results"] = AuthoringSchema::array_prop(Dictionary(), "Per-op JSON results");
	Dictionary diag_props;
	diag_props["op_index"] = AuthoringSchema::integer_prop("Zero-based op index (-1 for envelope errors)");
	diag_props["code"] = AuthoringSchema::string_prop("Machine-readable diagnostic code");
	diag_props["target"] = AuthoringSchema::string_prop("Node path, resource path, script:line, or command name");
	diag_props["message"] = AuthoringSchema::string_prop("Human-readable diagnostic message");
	diag_props["expected_schema"] = AuthoringSchema::object();
	resp_props["diagnostics"] = AuthoringSchema::array_prop(AuthoringSchema::object(diag_props, AuthoringSchema::req("op_index", "code", "target", "message")));
	Dictionary art_props;
	Array art_kinds;
	art_kinds.push_back("rgb");
	art_kinds.push_back("depth");
	art_kinds.push_back("node_id_mask");
	art_kinds.push_back("export_bin");
	art_props["kind"] = AuthoringSchema::string_prop("Artifact kind", art_kinds);
	art_props["path"] = AuthoringSchema::string_prop("Artifact file path on disk");
	resp_props["artifacts"] = AuthoringSchema::array_prop(AuthoringSchema::object(art_props, AuthoringSchema::req("kind", "path")));
	resp_env["properties"] = resp_props;
	resp_env["required"] = AuthoringSchema::req("id", "ok", "results", "diagnostics");
	out["response_envelope"] = resp_env;

	out["diagnostic_codes"] = get_diagnostic_codes();

	Array cmds_arr;
	Dictionary cmds_map;
	for (int i = 0; i < p_specs.size(); i++) {
		Dictionary spec_d = p_specs[i].to_dict();
		cmds_arr.push_back(spec_d);
		cmds_map[p_specs[i].cmd] = spec_d;
	}
	out["commands"] = cmds_arr;
	out["command_map"] = cmds_map;
	out["command_count"] = p_specs.size();
	return out;
}

static Array parse_enum_hint_names(const String &p_hint_string, HashMap<String, int64_t> *r_name_to_val = nullptr, HashSet<int64_t> *r_valid_vals = nullptr) {
	Array names;
	if (p_hint_string.is_empty()) {
		return names;
	}
	Vector<String> parts = p_hint_string.split(",", false);
	int64_t next_val = 0;
	for (int i = 0; i < parts.size(); i++) {
		String item = parts[i].strip_edges();
		if (item.is_empty()) {
			continue;
		}
		String name = item;
		int colon = item.find_char(':');
		if (colon >= 0) {
			name = item.substr(0, colon).strip_edges();
			String val_s = item.substr(colon + 1).strip_edges();
			if (val_s.is_valid_int()) {
				next_val = val_s.to_int();
			}
		}
		names.push_back(name);
		if (r_name_to_val) {
			(*r_name_to_val)[name] = next_val;
			(*r_name_to_val)[name.to_lower()] = next_val;
			(*r_name_to_val)[name.to_snake_case()] = next_val;
		}
		if (r_valid_vals) {
			r_valid_vals->insert(next_val);
		}
		next_val++;
	}
	return names;
}

Dictionary ProtocolSchema::variant_type_to_json_schema(Variant::Type p_type, PropertyHint p_hint, const String &p_hint_string) {
	Dictionary s;
	s["godot_type"] = Variant::get_type_name(p_type);

	switch (p_type) {
		case Variant::NIL: {
			s["type"] = "null";
		} break;
		case Variant::BOOL: {
			s["type"] = "boolean";
		} break;
		case Variant::INT: {
			if (p_hint == PROPERTY_HINT_ENUM && !p_hint_string.is_empty()) {
				Array enum_names = parse_enum_hint_names(p_hint_string);
				Array one_of;
				Dictionary int_s;
				int_s["type"] = "integer";
				Dictionary str_s;
				str_s["type"] = "string";
				str_s["enum"] = enum_names;
				one_of.push_back(int_s);
				one_of.push_back(str_s);
				s["oneOf"] = one_of;
				s["enum_names"] = enum_names;
			} else {
				s["type"] = "integer";
			}
		} break;
		case Variant::FLOAT: {
			s["type"] = "number";
		} break;
		case Variant::STRING:
		case Variant::STRING_NAME:
		case Variant::NODE_PATH: {
			s["type"] = "string";
			if (p_hint == PROPERTY_HINT_ENUM && !p_hint_string.is_empty()) {
				s["enum"] = parse_enum_hint_names(p_hint_string);
			}
		} break;
		case Variant::VECTOR2:
		case Variant::VECTOR2I: {
			s["type"] = "array";
			s["minItems"] = 2;
			s["maxItems"] = 2;
			Dictionary it;
			it["type"] = (p_type == Variant::VECTOR2I) ? "integer" : "number";
			s["items"] = it;
		} break;
		case Variant::VECTOR3:
		case Variant::VECTOR3I: {
			s["type"] = "array";
			s["minItems"] = 3;
			s["maxItems"] = 3;
			Dictionary it;
			it["type"] = (p_type == Variant::VECTOR3I) ? "integer" : "number";
			s["items"] = it;
		} break;
		case Variant::VECTOR4:
		case Variant::VECTOR4I:
		case Variant::QUATERNION:
		case Variant::PLANE:
		case Variant::RECT2:
		case Variant::RECT2I: {
			s["type"] = "array";
			s["minItems"] = 4;
			s["maxItems"] = 4;
			Dictionary it;
			it["type"] = (p_type == Variant::VECTOR4I || p_type == Variant::RECT2I) ? "integer" : "number";
			s["items"] = it;
		} break;
		case Variant::COLOR: {
			Array one_of;
			Dictionary arr_s;
			arr_s["type"] = "array";
			arr_s["minItems"] = 3;
			arr_s["maxItems"] = 4;
			Dictionary num_s;
			num_s["type"] = "number";
			arr_s["items"] = num_s;
			Dictionary hex_s;
			hex_s["type"] = "string";
			hex_s["description"] = "HTML hex color (#rrggbb or #rrggbbaa)";
			one_of.push_back(arr_s);
			one_of.push_back(hex_s);
			s["oneOf"] = one_of;
		} break;
		case Variant::TRANSFORM2D: {
			s["type"] = "array";
			s["minItems"] = 6;
			s["maxItems"] = 6;
			Dictionary it;
			it["type"] = "number";
			s["items"] = it;
		} break;
		case Variant::BASIS: {
			s["type"] = "array";
			s["minItems"] = 9;
			s["maxItems"] = 9;
			Dictionary it;
			it["type"] = "number";
			s["items"] = it;
		} break;
		case Variant::TRANSFORM3D: {
			s["type"] = "array";
			s["minItems"] = 12;
			s["maxItems"] = 12;
			Dictionary it;
			it["type"] = "number";
			s["items"] = it;
		} break;
		case Variant::AABB: {
			s["type"] = "array";
			s["minItems"] = 6;
			s["maxItems"] = 6;
			Dictionary it;
			it["type"] = "number";
			s["items"] = it;
		} break;
		case Variant::OBJECT: {
			Array one_of;
			Dictionary path_s;
			path_s["type"] = "string";
			path_s["description"] = "Resource path (res://... or uid://...)";
			Dictionary inline_s;
			inline_s["type"] = "object";
			inline_s["description"] = "Inline resource object {class, properties?}";
			Dictionary null_s;
			null_s["type"] = "null";
			one_of.push_back(path_s);
			one_of.push_back(inline_s);
			one_of.push_back(null_s);
			s["oneOf"] = one_of;
			if (!p_hint_string.is_empty()) {
				s["resource_class"] = p_hint_string;
			}
		} break;
		case Variant::DICTIONARY: {
			s["type"] = "object";
		} break;
		case Variant::ARRAY:
		case Variant::PACKED_BYTE_ARRAY:
		case Variant::PACKED_INT32_ARRAY:
		case Variant::PACKED_INT64_ARRAY:
		case Variant::PACKED_FLOAT32_ARRAY:
		case Variant::PACKED_FLOAT64_ARRAY:
		case Variant::PACKED_STRING_ARRAY:
		case Variant::PACKED_VECTOR2_ARRAY:
		case Variant::PACKED_VECTOR3_ARRAY:
		case Variant::PACKED_COLOR_ARRAY:
		case Variant::PACKED_VECTOR4_ARRAY: {
			s["type"] = "array";
		} break;
		default: {
			s["type"] = "string";
		} break;
	}
	return s;
}

Dictionary ProtocolSchema::property_info_to_json_schema(const PropertyInfo &p_info) {
	Dictionary s = variant_type_to_json_schema(p_info.type, p_info.hint, p_info.hint_string);
	if (!p_info.name.is_empty()) {
		s["property"] = p_info.name;
	}
	if (p_info.type == Variant::OBJECT && !p_info.class_name.is_empty()) {
		s["class_name"] = String(p_info.class_name);
	}
	return s;
}

Variant ProtocolSchema::to_json_compatible(const Variant &p_val) {
	switch (p_val.get_type()) {
		case Variant::NIL:
		case Variant::BOOL:
		case Variant::INT:
		case Variant::FLOAT:
		case Variant::STRING:
			return p_val;
		case Variant::STRING_NAME:
			return String(StringName(p_val));
		case Variant::NODE_PATH:
			return String(NodePath(p_val));
		case Variant::VECTOR2: {
			Vector2 v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			return a;
		}
		case Variant::VECTOR2I: {
			Vector2i v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			return a;
		}
		case Variant::VECTOR3: {
			Vector3 v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			a.push_back(v.z);
			return a;
		}
		case Variant::VECTOR3I: {
			Vector3i v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			a.push_back(v.z);
			return a;
		}
		case Variant::VECTOR4: {
			Vector4 v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			a.push_back(v.z);
			a.push_back(v.w);
			return a;
		}
		case Variant::VECTOR4I: {
			Vector4i v = p_val;
			Array a;
			a.push_back(v.x);
			a.push_back(v.y);
			a.push_back(v.z);
			a.push_back(v.w);
			return a;
		}
		case Variant::RECT2: {
			Rect2 r = p_val;
			Array a;
			a.push_back(r.position.x);
			a.push_back(r.position.y);
			a.push_back(r.size.x);
			a.push_back(r.size.y);
			return a;
		}
		case Variant::RECT2I: {
			Rect2i r = p_val;
			Array a;
			a.push_back(r.position.x);
			a.push_back(r.position.y);
			a.push_back(r.size.x);
			a.push_back(r.size.y);
			return a;
		}
		case Variant::COLOR: {
			Color c = p_val;
			Array a;
			a.push_back(c.r);
			a.push_back(c.g);
			a.push_back(c.b);
			a.push_back(c.a);
			return a;
		}
		case Variant::QUATERNION: {
			Quaternion q = p_val;
			Array a;
			a.push_back(q.x);
			a.push_back(q.y);
			a.push_back(q.z);
			a.push_back(q.w);
			return a;
		}
		case Variant::PLANE: {
			Plane p = p_val;
			Array a;
			a.push_back(p.normal.x);
			a.push_back(p.normal.y);
			a.push_back(p.normal.z);
			a.push_back(p.d);
			return a;
		}
		case Variant::AABB: {
			AABB b = p_val;
			Array a;
			a.push_back(b.position.x);
			a.push_back(b.position.y);
			a.push_back(b.position.z);
			a.push_back(b.size.x);
			a.push_back(b.size.y);
			a.push_back(b.size.z);
			return a;
		}
		case Variant::TRANSFORM2D: {
			Transform2D t = p_val;
			Array a;
			a.push_back(t.columns[0].x);
			a.push_back(t.columns[0].y);
			a.push_back(t.columns[1].x);
			a.push_back(t.columns[1].y);
			a.push_back(t.columns[2].x);
			a.push_back(t.columns[2].y);
			return a;
		}
		case Variant::BASIS: {
			Basis b = p_val;
			Array a;
			for (int r = 0; r < 3; r++) {
				for (int c = 0; c < 3; c++) {
					a.push_back(b.rows[r][c]);
				}
			}
			return a;
		}
		case Variant::TRANSFORM3D: {
			Transform3D t = p_val;
			Array a;
			for (int r = 0; r < 3; r++) {
				for (int c = 0; c < 3; c++) {
					a.push_back(t.basis.rows[r][c]);
				}
			}
			a.push_back(t.origin.x);
			a.push_back(t.origin.y);
			a.push_back(t.origin.z);
			return a;
		}
		case Variant::DICTIONARY: {
			Dictionary src = p_val;
			Dictionary dst;
			Array keys = src.keys();
			for (int i = 0; i < keys.size(); i++) {
				dst[String(keys[i])] = to_json_compatible(src[keys[i]]);
			}
			return dst;
		}
		case Variant::ARRAY: {
			Array src = p_val;
			Array dst;
			dst.resize(src.size());
			for (int i = 0; i < src.size(); i++) {
				dst[i] = to_json_compatible(src[i]);
			}
			return dst;
		}
		case Variant::PACKED_STRING_ARRAY: {
			PackedStringArray psa = p_val;
			Array dst;
			for (int i = 0; i < psa.size(); i++) {
				dst.push_back(psa[i]);
			}
			return dst;
		}
		case Variant::PACKED_INT32_ARRAY: {
			PackedInt32Array pia = p_val;
			Array dst;
			for (int i = 0; i < pia.size(); i++) {
				dst.push_back(pia[i]);
			}
			return dst;
		}
		case Variant::PACKED_INT64_ARRAY: {
			PackedInt64Array pia = p_val;
			Array dst;
			for (int i = 0; i < pia.size(); i++) {
				dst.push_back(pia[i]);
			}
			return dst;
		}
		case Variant::PACKED_FLOAT32_ARRAY: {
			PackedFloat32Array pfa = p_val;
			Array dst;
			for (int i = 0; i < pfa.size(); i++) {
				dst.push_back(pfa[i]);
			}
			return dst;
		}
		case Variant::PACKED_FLOAT64_ARRAY: {
			PackedFloat64Array pfa = p_val;
			Array dst;
			for (int i = 0; i < pfa.size(); i++) {
				dst.push_back(pfa[i]);
			}
			return dst;
		}
		case Variant::PACKED_VECTOR2_ARRAY: {
			PackedVector2Array pva = p_val;
			Array dst;
			for (int i = 0; i < pva.size(); i++) {
				dst.push_back(to_json_compatible(pva[i]));
			}
			return dst;
		}
		case Variant::PACKED_VECTOR3_ARRAY: {
			PackedVector3Array pva = p_val;
			Array dst;
			for (int i = 0; i < pva.size(); i++) {
				dst.push_back(to_json_compatible(pva[i]));
			}
			return dst;
		}
		case Variant::PACKED_COLOR_ARRAY: {
			PackedColorArray pca = p_val;
			Array dst;
			for (int i = 0; i < pca.size(); i++) {
				dst.push_back(to_json_compatible(pca[i]));
			}
			return dst;
		}
		case Variant::OBJECT: {
			Object *obj = p_val.get_validated_object();
			if (!obj) {
				return Variant();
			}
			Resource *res = Object::cast_to<Resource>(obj);
			if (res) {
				if (!res->get_path().is_empty() && !res->get_path().contains("::")) {
					return res->get_path();
				}
				Dictionary d;
				d["class"] = res->get_class();
				if (!res->get_path().is_empty()) {
					d["path"] = res->get_path();
				}
				return d;
			}
			Dictionary d;
			d["class"] = obj->get_class();
			return d;
		}
		default:
			return String(p_val);
	}
}

bool ProtocolSchema::from_json_compatible(const Variant &p_val, Variant::Type p_expected_type, Variant &r_out, PropertyHint p_hint, const String &p_hint_string, String *r_error, String *r_error_code) {
	auto fail = [&](const String &p_msg, const String &p_code = "INVALID_PROPERTY_TYPE") {
		if (r_error) {
			*r_error = p_msg;
		}
		if (r_error_code) {
			*r_error_code = p_code;
		}
		return false;
	};

	if (p_expected_type == Variant::NIL) {
		r_out = p_val;
		return true;
	}

	switch (p_expected_type) {
		case Variant::BOOL: {
			if (p_val.get_type() != Variant::BOOL) {
				return fail("Expected boolean.");
			}
			r_out = bool(p_val);
			return true;
		}
		case Variant::INT: {
			if (p_hint == PROPERTY_HINT_ENUM && !p_hint_string.is_empty()) {
				HashMap<String, int64_t> name_to_val;
				HashSet<int64_t> valid_vals;
				parse_enum_hint_names(p_hint_string, &name_to_val, &valid_vals);
				if (p_val.get_type() == Variant::STRING) {
					String s = String(p_val).strip_edges();
					if (name_to_val.has(s)) {
						r_out = name_to_val[s];
						return true;
					}
					if (name_to_val.has(s.to_lower())) {
						r_out = name_to_val[s.to_lower()];
						return true;
					}
					return fail(vformat("Unknown enum value '%s' (expected one of: %s).", s, p_hint_string));
				}
				int64_t iv = 0;
				if (!is_json_integer(p_val, iv)) {
					return fail(vformat("Expected integer or enum name (%s).", p_hint_string));
				}
				if (!valid_vals.is_empty() && !valid_vals.has(iv)) {
					return fail(vformat("Enum integer %lld out of valid set (%s).", (long long)iv, p_hint_string));
				}
				r_out = iv;
				return true;
			}
			int64_t iv = 0;
			if (!is_json_integer(p_val, iv)) {
				return fail("Expected integer.");
			}
			r_out = iv;
			return true;
		}
		case Variant::FLOAT: {
			double dv = 0.0;
			if (!is_json_number(p_val, dv)) {
				return fail("Expected number.");
			}
			r_out = dv;
			return true;
		}
		case Variant::STRING: {
			if (p_val.get_type() != Variant::STRING) {
				return fail("Expected string.");
			}
			r_out = String(p_val);
			return true;
		}
		case Variant::STRING_NAME: {
			if (p_val.get_type() != Variant::STRING && p_val.get_type() != Variant::STRING_NAME) {
				return fail("Expected string.");
			}
			r_out = StringName(String(p_val));
			return true;
		}
		case Variant::NODE_PATH: {
			if (p_val.get_type() != Variant::STRING && p_val.get_type() != Variant::NODE_PATH) {
				return fail("Expected NodePath string.");
			}
			r_out = NodePath(String(p_val));
			return true;
		}
		case Variant::VECTOR2: {
			if (p_val.get_type() == Variant::VECTOR2) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 2, nums)) {
				r_out = Vector2(nums[0], nums[1]);
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				double x = 0, y = 0;
				if (d.has("x") && d.has("y") && is_json_number(d["x"], x) && is_json_number(d["y"], y)) {
					r_out = Vector2(x, y);
					return true;
				}
			}
			return fail("Expected Vector2 as [x, y] or {x, y}.");
		}
		case Variant::VECTOR2I: {
			if (p_val.get_type() == Variant::VECTOR2I) {
				r_out = p_val;
				return true;
			}
			Vector<int64_t> nums;
			if (extract_int_array(p_val, 2, nums)) {
				r_out = Vector2i(nums[0], nums[1]);
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				int64_t x = 0, y = 0;
				if (d.has("x") && d.has("y") && is_json_integer(d["x"], x) && is_json_integer(d["y"], y)) {
					r_out = Vector2i(x, y);
					return true;
				}
			}
			return fail("Expected Vector2i as [x, y] integers.");
		}
		case Variant::VECTOR3: {
			if (p_val.get_type() == Variant::VECTOR3) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 3, nums)) {
				r_out = Vector3(nums[0], nums[1], nums[2]);
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				double x = 0, y = 0, z = 0;
				if (d.has("x") && d.has("y") && d.has("z") && is_json_number(d["x"], x) && is_json_number(d["y"], y) && is_json_number(d["z"], z)) {
					r_out = Vector3(x, y, z);
					return true;
				}
			}
			return fail("Expected Vector3 as [x, y, z] or {x, y, z}.");
		}
		case Variant::VECTOR3I: {
			if (p_val.get_type() == Variant::VECTOR3I) {
				r_out = p_val;
				return true;
			}
			Vector<int64_t> nums;
			if (extract_int_array(p_val, 3, nums)) {
				r_out = Vector3i(nums[0], nums[1], nums[2]);
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				int64_t x = 0, y = 0, z = 0;
				if (d.has("x") && d.has("y") && d.has("z") && is_json_integer(d["x"], x) && is_json_integer(d["y"], y) && is_json_integer(d["z"], z)) {
					r_out = Vector3i(x, y, z);
					return true;
				}
			}
			return fail("Expected Vector3i as [x, y, z] integers.");
		}
		case Variant::VECTOR4: {
			if (p_val.get_type() == Variant::VECTOR4) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 4, nums)) {
				r_out = Vector4(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			return fail("Expected Vector4 as [x, y, z, w].");
		}
		case Variant::VECTOR4I: {
			if (p_val.get_type() == Variant::VECTOR4I) {
				r_out = p_val;
				return true;
			}
			Vector<int64_t> nums;
			if (extract_int_array(p_val, 4, nums)) {
				r_out = Vector4i(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			return fail("Expected Vector4i as [x, y, z, w] integers.");
		}
		case Variant::QUATERNION: {
			if (p_val.get_type() == Variant::QUATERNION) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 4, nums)) {
				r_out = Quaternion(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			return fail("Expected Quaternion as [x, y, z, w].");
		}
		case Variant::PLANE: {
			if (p_val.get_type() == Variant::PLANE) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 4, nums)) {
				r_out = Plane(Vector3(nums[0], nums[1], nums[2]), nums[3]);
				return true;
			}
			return fail("Expected Plane as [nx, ny, nz, d].");
		}
		case Variant::RECT2: {
			if (p_val.get_type() == Variant::RECT2) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 4, nums)) {
				r_out = Rect2(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			return fail("Expected Rect2 as [x, y, w, h].");
		}
		case Variant::RECT2I: {
			if (p_val.get_type() == Variant::RECT2I) {
				r_out = p_val;
				return true;
			}
			Vector<int64_t> nums;
			if (extract_int_array(p_val, 4, nums)) {
				r_out = Rect2i(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			return fail("Expected Rect2i as [x, y, w, h] integers.");
		}
		case Variant::AABB: {
			if (p_val.get_type() == Variant::AABB) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 6, nums)) {
				r_out = AABB(Vector3(nums[0], nums[1], nums[2]), Vector3(nums[3], nums[4], nums[5]));
				return true;
			}
			return fail("Expected AABB as [px, py, pz, sx, sy, sz].");
		}
		case Variant::COLOR: {
			if (p_val.get_type() == Variant::COLOR) {
				r_out = p_val;
				return true;
			}
			if (p_val.get_type() == Variant::STRING) {
				String s = p_val;
				if (Color::html_is_valid(s)) {
					r_out = Color::html(s);
					return true;
				}
				return fail(vformat("Invalid HTML color string '%s'.", s));
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 4, nums)) {
				r_out = Color(nums[0], nums[1], nums[2], nums[3]);
				return true;
			}
			if (extract_double_array(p_val, 3, nums)) {
				r_out = Color(nums[0], nums[1], nums[2], 1.0);
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				double r = 0, g = 0, b = 0, a = 1.0;
				if (d.has("r") && d.has("g") && d.has("b") && is_json_number(d["r"], r) && is_json_number(d["g"], g) && is_json_number(d["b"], b)) {
					if (d.has("a")) {
						is_json_number(d["a"], a);
					}
					r_out = Color(r, g, b, a);
					return true;
				}
			}
			return fail("Expected Color as [r, g, b, a], [r, g, b], or HTML hex string.");
		}
		case Variant::TRANSFORM2D: {
			if (p_val.get_type() == Variant::TRANSFORM2D) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 6, nums)) {
				r_out = Transform2D(nums[0], nums[1], nums[2], nums[3], nums[4], nums[5]);
				return true;
			}
			return fail("Expected Transform2D as 6-element float array.");
		}
		case Variant::BASIS: {
			if (p_val.get_type() == Variant::BASIS) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 9, nums)) {
				Basis b;
				for (int r = 0; r < 3; r++) {
					for (int c = 0; c < 3; c++) {
						b.rows[r][c] = nums[r * 3 + c];
					}
				}
				r_out = b;
				return true;
			}
			return fail("Expected Basis as 9-element float array.");
		}
		case Variant::TRANSFORM3D: {
			if (p_val.get_type() == Variant::TRANSFORM3D) {
				r_out = p_val;
				return true;
			}
			Vector<double> nums;
			if (extract_double_array(p_val, 12, nums)) {
				Transform3D t;
				for (int r = 0; r < 3; r++) {
					for (int c = 0; c < 3; c++) {
						t.basis.rows[r][c] = nums[r * 3 + c];
					}
				}
				t.origin = Vector3(nums[9], nums[10], nums[11]);
				r_out = t;
				return true;
			}
			return fail("Expected Transform3D as 12-element float array.");
		}
		case Variant::OBJECT: {
			if (p_val.get_type() == Variant::NIL) {
				r_out = Ref<Resource>();
				return true;
			}
			if (p_val.get_type() == Variant::OBJECT) {
				r_out = p_val;
				return true;
			}
			if (p_val.get_type() == Variant::STRING) {
				String path = p_val;
				if (path.is_empty()) {
					r_out = Ref<Resource>();
					return true;
				}
				if (path.begins_with("uid://")) {
					ResourceUID::ID uid = ResourceUID::get_singleton()->text_to_id(path);
					if (uid == ResourceUID::INVALID_ID || !ResourceUID::get_singleton()->has_id(uid)) {
						return fail(vformat("Unresolved ResourceUID '%s'.", path), "MISSING_UID");
					}
					path = ResourceUID::get_singleton()->get_id_path(uid);
				}
				Ref<Resource> res = ResourceLoader::load(path);
				if (res.is_null()) {
					return fail(vformat("Failed to load Resource '%s'.", path), "RESOURCE_NOT_FOUND");
				}
				if (!p_hint_string.is_empty() && p_hint_string.find_char(',') < 0 && ClassDB::class_exists(StringName(p_hint_string))) {
					if (!res->is_class(p_hint_string)) {
						return fail(vformat("Resource '%s' is class '%s', expected '%s'.", path, res->get_class(), p_hint_string));
					}
				}
				r_out = res;
				return true;
			}
			if (p_val.get_type() == Variant::DICTIONARY) {
				Dictionary d = p_val;
				String cls = d.has("class") ? String(d["class"]) : String(d.get("type", ""));
				if (cls.is_empty()) {
					return fail("Inline Resource object requires 'class' string.");
				}
				if (!ClassDB::class_exists(StringName(cls)) || !ClassDB::can_instantiate(StringName(cls))) {
					return fail(vformat("Unknown or non-instantiable Resource class '%s'.", cls), "UNKNOWN_CLASS");
				}
				Variant inst = ClassDB::instantiate(StringName(cls));
				Ref<Resource> res = inst;
				if (res.is_null()) {
					Object *raw = inst.get_validated_object();
					if (raw) {
						memdelete(raw);
					}
					return fail(vformat("Class '%s' is not a Resource.", cls));
				}
				if (d.has("properties") && d["properties"].get_type() == Variant::DICTIONARY) {
					Dictionary props = d["properties"];
					Array pkeys = props.keys();
					for (int i = 0; i < pkeys.size(); i++) {
						String pname = pkeys[i];
						Variant converted;
						AuthoringDiagnostic sub_err;
						if (!validate_and_convert_property(StringName(cls), pname, props[pname], converted, sub_err, res.ptr())) {
							return fail(sub_err.message, sub_err.code);
						}
						res->set(StringName(pname), converted);
					}
				}
				r_out = res;
				return true;
			}
			return fail("Expected Resource path string (res:// or uid://), inline {class, properties}, or null.");
		}
		case Variant::ARRAY: {
			if (p_val.get_type() != Variant::ARRAY) {
				return fail("Expected array.");
			}
			r_out = Array(p_val);
			return true;
		}
		case Variant::DICTIONARY: {
			if (p_val.get_type() != Variant::DICTIONARY) {
				return fail("Expected object/dictionary.");
			}
			r_out = Dictionary(p_val);
			return true;
		}
		case Variant::PACKED_STRING_ARRAY: {
			if (p_val.get_type() != Variant::ARRAY) {
				return fail("Expected array of strings.");
			}
			Array a = p_val;
			PackedStringArray out;
			out.resize(a.size());
			for (int i = 0; i < a.size(); i++) {
				if (a[i].get_type() != Variant::STRING) {
					return fail("Expected string element in PackedStringArray.");
				}
				out.write[i] = String(a[i]);
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_INT32_ARRAY: {
			Vector<int64_t> nums;
			if (!extract_int_array(p_val, -1, nums)) {
				return fail("Expected array of integers.");
			}
			PackedInt32Array out;
			out.resize(nums.size());
			for (int i = 0; i < nums.size(); i++) {
				out.write[i] = int32_t(nums[i]);
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_INT64_ARRAY: {
			Vector<int64_t> nums;
			if (!extract_int_array(p_val, -1, nums)) {
				return fail("Expected array of integers.");
			}
			PackedInt64Array out;
			out.resize(nums.size());
			for (int i = 0; i < nums.size(); i++) {
				out.write[i] = nums[i];
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_FLOAT32_ARRAY: {
			Vector<double> nums;
			if (!extract_double_array(p_val, -1, nums)) {
				return fail("Expected array of numbers.");
			}
			PackedFloat32Array out;
			out.resize(nums.size());
			for (int i = 0; i < nums.size(); i++) {
				out.write[i] = float(nums[i]);
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_FLOAT64_ARRAY: {
			Vector<double> nums;
			if (!extract_double_array(p_val, -1, nums)) {
				return fail("Expected array of numbers.");
			}
			PackedFloat64Array out;
			out.resize(nums.size());
			for (int i = 0; i < nums.size(); i++) {
				out.write[i] = nums[i];
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_VECTOR2_ARRAY: {
			if (p_val.get_type() != Variant::ARRAY) {
				return fail("Expected array of [x, y] Vector2 elements.");
			}
			Array a = p_val;
			PackedVector2Array out;
			out.resize(a.size());
			for (int i = 0; i < a.size(); i++) {
				Variant elem;
				if (!from_json_compatible(a[i], Variant::VECTOR2, elem)) {
					return fail(vformat("Invalid Vector2 at index %d.", i));
				}
				out.write[i] = Vector2(elem);
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_VECTOR3_ARRAY: {
			if (p_val.get_type() != Variant::ARRAY) {
				return fail("Expected array of [x, y, z] Vector3 elements.");
			}
			Array a = p_val;
			PackedVector3Array out;
			out.resize(a.size());
			for (int i = 0; i < a.size(); i++) {
				Variant elem;
				if (!from_json_compatible(a[i], Variant::VECTOR3, elem)) {
					return fail(vformat("Invalid Vector3 at index %d.", i));
				}
				out.write[i] = Vector3(elem);
			}
			r_out = out;
			return true;
		}
		case Variant::PACKED_COLOR_ARRAY: {
			if (p_val.get_type() != Variant::ARRAY) {
				return fail("Expected array of Color elements.");
			}
			Array a = p_val;
			PackedColorArray out;
			out.resize(a.size());
			for (int i = 0; i < a.size(); i++) {
				Variant elem;
				if (!from_json_compatible(a[i], Variant::COLOR, elem)) {
					return fail(vformat("Invalid Color at index %d.", i));
				}
				out.write[i] = Color(elem);
			}
			r_out = out;
			return true;
		}
		default:
			r_out = p_val;
			return true;
	}
}

bool ProtocolSchema::validate_and_convert_property(const StringName &p_class_name, const String &p_prop_name, const Variant &p_json_val, Variant &r_converted, AuthoringDiagnostic &r_err, Object *p_instance) {
	if (!ClassDB::class_exists(p_class_name)) {
		r_err.code = "UNKNOWN_CLASS";
		r_err.target = String(p_class_name);
		r_err.message = vformat("Class '%s' does not exist in ClassDB.", String(p_class_name));
		return false;
	}

	PropertyInfo found_pi;
	bool found = false;

	// First inspect live instance property list (captures script-exported properties and dynamic properties like shader parameters).
	if (p_instance) {
		List<PropertyInfo> inst_props;
		p_instance->get_property_list(&inst_props);
		for (const PropertyInfo &pi : inst_props) {
			if (pi.name == p_prop_name) {
				found_pi = pi;
				found = true;
				break;
			}
		}
	}

	if (!found) {
		List<PropertyInfo> class_props;
		ClassDB::get_property_list(p_class_name, &class_props, false);
		for (const PropertyInfo &pi : class_props) {
			if (pi.name == p_prop_name) {
				found_pi = pi;
				found = true;
				break;
			}
		}
	}

	if (!found) {
		r_err.code = "UNKNOWN_PROPERTY";
		r_err.target = vformat("%s.%s", String(p_class_name), p_prop_name);
		r_err.message = vformat("Property '%s' does not exist on class '%s'.", p_prop_name, String(p_class_name));
		Dictionary schema;
		schema["class"] = String(p_class_name);
		Array valid_names;
		List<PropertyInfo> class_props;
		ClassDB::get_property_list(p_class_name, &class_props, false);
		for (const PropertyInfo &pi : class_props) {
			if ((pi.usage & PROPERTY_USAGE_STORAGE) || (pi.usage & PROPERTY_USAGE_EDITOR)) {
				if (!(pi.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP | PROPERTY_USAGE_CATEGORY))) {
					valid_names.push_back(pi.name);
				}
			}
		}
		schema["valid_properties"] = valid_names;
		r_err.expected_schema = schema;
		return false;
	}

	// Support "script" property explicitly (Variant::OBJECT with Resource hint).
	Variant::Type expected_type = found_pi.type;
	PropertyHint hint = found_pi.hint;
	String hint_string = found_pi.hint_string;
	if (p_prop_name == "script" && expected_type == Variant::NIL) {
		expected_type = Variant::OBJECT;
		hint_string = "Script";
	}

	String err_msg;
	String err_code;
	if (!from_json_compatible(p_json_val, expected_type, r_converted, hint, hint_string, &err_msg, &err_code)) {
		r_err.code = err_code.is_empty() ? String("INVALID_PROPERTY_TYPE") : err_code;
		r_err.target = vformat("%s.%s", String(p_class_name), p_prop_name);
		r_err.message = vformat("Invalid value for property '%s.%s': %s", String(p_class_name), p_prop_name, err_msg);
		r_err.expected_schema = property_info_to_json_schema(found_pi);
		return false;
	}

	return true;
}

Dictionary ProtocolSchema::class_info_to_dict(const StringName &p_class_name, bool p_include_inherited) {
	Dictionary out;
	out["class"] = String(p_class_name);
	out["parent"] = String(ClassDB::get_parent_class(p_class_name));
	out["instantiable"] = ClassDB::can_instantiate(p_class_name);
	out["is_virtual"] = ClassDB::is_virtual(p_class_name);

	Array props_arr;
	List<PropertyInfo> props;
	ClassDB::get_property_list(p_class_name, &props, !p_include_inherited);
	for (const PropertyInfo &pi : props) {
		if (pi.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP | PROPERTY_USAGE_CATEGORY)) {
			continue;
		}
		Dictionary pd = property_info_to_json_schema(pi);
		pd["name"] = pi.name;
		pd["usage"] = int64_t(pi.usage);
		props_arr.push_back(pd);
	}
	out["properties"] = props_arr;

	Array signals_arr;
	List<MethodInfo> signals;
	ClassDB::get_signal_list(p_class_name, &signals, !p_include_inherited);
	for (const MethodInfo &mi : signals) {
		Dictionary sd;
		sd["name"] = mi.name;
		Array args;
		for (const PropertyInfo &arg : mi.arguments) {
			Dictionary ad;
			ad["name"] = arg.name;
			ad["type"] = Variant::get_type_name(arg.type);
			args.push_back(ad);
		}
		sd["arguments"] = args;
		signals_arr.push_back(sd);
	}
	out["signals"] = signals_arr;

	Array methods_arr;
	List<MethodInfo> methods;
	ClassDB::get_method_list(p_class_name, &methods, !p_include_inherited);
	for (const MethodInfo &mi : methods) {
		if (mi.name.begins_with("_")) {
			continue;
		}
		Dictionary md;
		md["name"] = mi.name;
		md["return_type"] = Variant::get_type_name(mi.return_val.type);
		Array args;
		for (const PropertyInfo &arg : mi.arguments) {
			Dictionary ad;
			ad["name"] = arg.name;
			ad["type"] = Variant::get_type_name(arg.type);
			args.push_back(ad);
		}
		md["arguments"] = args;
		methods_arr.push_back(md);
	}
	out["methods"] = methods_arr;

	Dictionary enums_dict;
	List<StringName> enum_names;
	ClassDB::get_enum_list(p_class_name, &enum_names, !p_include_inherited);
	for (const StringName &en : enum_names) {
		Dictionary evals;
		List<StringName> consts;
		ClassDB::get_enum_constants(p_class_name, en, &consts, !p_include_inherited);
		for (const StringName &c : consts) {
			bool valid = false;
			int64_t val = ClassDB::get_integer_constant(p_class_name, c, &valid);
			if (valid) {
				evals[String(c)] = val;
			}
		}
		enums_dict[String(en)] = evals;
	}
	out["enums"] = enums_dict;

	return out;
}

Vector<AuthoringCommandSpec> SystemService::get_command_specs() const {
	Vector<AuthoringCommandSpec> specs;

	{
		AuthoringCommandSpec s;
		s.cmd = "system.ping";
		s.summary = "Health check returning daemon version, active rendering driver, PID, and project root.";
		s.args_schema = AuthoringSchema::object();
		Dictionary rprops;
		rprops["pong"] = AuthoringSchema::boolean_prop();
		rprops["version"] = AuthoringSchema::string_prop();
		rprops["rendering_driver"] = AuthoringSchema::string_prop();
		rprops["project_root"] = AuthoringSchema::string_prop();
		rprops["pid"] = AuthoringSchema::integer_prop();
		s.result_schema = AuthoringSchema::object(rprops);
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "system.schema";
		s.summary = "Export complete single-source JSON Schema for all registered daemon commands, arguments, results, and diagnostic codes.";
		Dictionary props;
		props["domain"] = AuthoringSchema::string_prop("Optional domain filter (e.g. 'scene', 'asset', 'sim')");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "system.class_info";
		s.summary = "Inspect a Godot ClassDB class (parent, properties with JSON schemas, signals, methods, enums).";
		Dictionary props;
		props["class_name"] = AuthoringSchema::string_prop("Godot ClassDB class name (e.g. 'Node3D', 'CharacterBody3D')");
		props["include_inherited"] = AuthoringSchema::boolean_prop("Include inherited members (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("class_name"));
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "system.list_classes";
		s.summary = "List registered Godot ClassDB classes with optional parent, instantiable, or prefix filters.";
		Dictionary props;
		props["parent_class"] = AuthoringSchema::string_prop("Only return classes inheriting from this class");
		props["instantiable_only"] = AuthoringSchema::boolean_prop("Only return instantiable classes");
		props["prefix"] = AuthoringSchema::string_prop("Optional case-sensitive class name prefix filter");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult SystemService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (p_cmd == "system.ping") {
		Dictionary res;
		res["pong"] = true;
		res["version"] = String(GODOT_VERSION_FULL_CONFIG);
		res["project_root"] = p_ctx.project_root;
		res["pid"] = int64_t(OS::get_singleton()->get_process_id());
		res["uptime_ms"] = int64_t(OS::get_singleton()->get_ticks_msec());
		String driver = "dummy";
		if (RenderingServer::get_singleton()) {
			driver = RenderingServer::get_singleton()->get_current_rendering_driver_name();
		}
		res["rendering_driver"] = driver;
		res["command_count"] = AuthoringServiceRegistry::get_all_command_specs().size();
		return AuthoringOpResult::success(res);
	}

	if (p_cmd == "system.schema") {
		Vector<AuthoringCommandSpec> all_specs = AuthoringServiceRegistry::get_all_command_specs();
		String domain_filter = p_args.get("domain", "");
		if (!domain_filter.is_empty()) {
			Vector<AuthoringCommandSpec> filtered;
			String prefix = domain_filter + ".";
			for (int i = 0; i < all_specs.size(); i++) {
				if (all_specs[i].cmd.begins_with(prefix)) {
					filtered.push_back(all_specs[i]);
				}
			}
			return AuthoringOpResult::success(ProtocolSchema::export_full_schema(filtered));
		}
		return AuthoringOpResult::success(ProtocolSchema::export_full_schema(all_specs));
	}

	if (p_cmd == "system.class_info") {
		String cname = p_args.get("class_name", "");
		bool include_inherited = p_args.has("include_inherited") ? bool(p_args["include_inherited"]) : true;
		if (!ClassDB::class_exists(StringName(cname))) {
			return AuthoringOpResult::failure("UNKNOWN_CLASS", cname, vformat("Class '%s' does not exist in ClassDB.", cname));
		}
		return AuthoringOpResult::success(ProtocolSchema::class_info_to_dict(StringName(cname), include_inherited));
	}

	if (p_cmd == "system.list_classes") {
		String parent_class = p_args.get("parent_class", "");
		bool instantiable_only = bool(p_args.get("instantiable_only", false));
		String prefix = p_args.get("prefix", "");

		if (!parent_class.is_empty() && !ClassDB::class_exists(StringName(parent_class))) {
			return AuthoringOpResult::failure("UNKNOWN_CLASS", parent_class, vformat("Parent class '%s' does not exist in ClassDB.", parent_class));
		}

		LocalVector<StringName> classes;
		if (!parent_class.is_empty()) {
			ClassDB::get_inheriters_from_class(StringName(parent_class), classes);
		} else {
			ClassDB::get_class_list(classes);
		}

		Vector<String> names;
		for (const StringName &cn : classes) {
			if (instantiable_only && !ClassDB::can_instantiate(cn)) {
				continue;
			}
			String s = String(cn);
			if (!prefix.is_empty() && !s.begins_with(prefix)) {
				continue;
			}
			names.push_back(s);
		}
		names.sort();

		Array arr;
		for (int i = 0; i < names.size(); i++) {
			arr.push_back(names[i]);
		}
		Dictionary res;
		res["count"] = arr.size();
		res["classes"] = arr;
		return AuthoringOpResult::success(res);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("Unknown system command '%s'.", p_cmd));
}

void register_system_service() {
	AuthoringServiceRegistry::register_service(memnew(SystemService));
}
