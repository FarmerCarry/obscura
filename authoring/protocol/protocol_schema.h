/**************************************************************************/
/*  protocol_schema.h                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"
#include "core/error/error_list.h"
#include "core/object/object.h"
#include "core/string/string_name.h"

#include <string>

struct DaemonOp {
	String cmd;
	Dictionary args;
};

struct DaemonRequest {
	String id;
	bool atomic = true; // default true — roll back batch on first op failure
	bool is_jsonrpc = false; // true when decoded from {"jsonrpc":"2.0",...}
	bool has_jsonrpc_numeric_id = false;
	Variant raw_id; // preserves original JSON-RPC id type if needed
	Vector<DaemonOp> ops;
};

struct DaemonResponse {
	String id;
	bool ok = true;
	Array results;
	Vector<AuthoringDiagnostic> diagnostics;
	Vector<AuthoringArtifact> artifacts;

	Dictionary to_dict() const;
	String to_json() const;
	std::string to_utf8_json() const;

	Dictionary to_jsonrpc_dict(const Variant &p_raw_id = Variant()) const;
	String to_jsonrpc_json(const Variant &p_raw_id = Variant()) const;
	std::string to_jsonrpc_utf8_json(const Variant &p_raw_id = Variant()) const;
};

class ProtocolSchema {
public:
	// Accepts both native DaemonRequest {id, atomic?, ops:[{cmd,args}]}
	// and JSON-RPC 2.0 {jsonrpc:"2.0", id, method:"daemon.execute"|"<cmd>", params}.
	static Error parse_request(const String &p_json_line, DaemonRequest &r_req, AuthoringDiagnostic &r_err);

	// Pre-compiles AuthoringCommandSpec::args_schema into a flat zero-allocation validator.
	static void compile_command_schema(const Dictionary &p_args_schema, CompiledCommandSchema &r_out);

	// Validates command arguments against AuthoringCommandSpec::args_schema (uses pre-compiled schema when available).
	static bool validate_args(const AuthoringCommandSpec &p_spec, const Dictionary &p_args, AuthoringDiagnostic &r_err, const CompiledCommandSchema *p_compiled = nullptr);

	// Clears internal static caches (called from AuthoringServiceRegistry::clear() before exit).
	static void clear_caches();

	// Exports complete single-source JSON Schema describing envelopes, commands, args/result schemas, and diagnostic codes.
	static Dictionary export_full_schema(const Vector<AuthoringCommandSpec> &p_specs);

	// ClassDB & Variant JSON Schema / strict conversion utilities.
	static Dictionary variant_type_to_json_schema(Variant::Type p_type, PropertyHint p_hint = PROPERTY_HINT_NONE, const String &p_hint_string = String());
	static Dictionary property_info_to_json_schema(const PropertyInfo &p_info);

	// Converts any Godot Variant into a strictly JSON-serializable Variant (Vectors -> arrays, Colors -> [r,g,b,a], etc.).
	static Variant to_json_compatible(const Variant &p_val);

	// Converts a JSON-decoded Variant into a strongly typed Godot Variant matching p_expected_type / p_hint.
	// Returns true on success; populates r_error on strict type/enum/UID mismatch.
	static bool from_json_compatible(const Variant &p_val, Variant::Type p_expected_type, Variant &r_out, PropertyHint p_hint = PROPERTY_HINT_NONE, const String &p_hint_string = String(), String *r_error = nullptr, String *r_error_code = nullptr);

	// Strict ClassDB property lookup + validation + conversion (checks UNKNOWN_CLASS, UNKNOWN_PROPERTY, INVALID_PROPERTY_TYPE, MISSING_UID).
	// Populates r_err with expected_schema on failure.
	static bool validate_and_convert_property(const StringName &p_class_name, const String &p_prop_name, const Variant &p_json_val, Variant &r_converted, AuthoringDiagnostic &r_err, Object *p_instance = nullptr);

	// Exports ClassDB introspection dictionary for system.class_info.
	static Dictionary class_info_to_dict(const StringName &p_class_name, bool p_include_inherited = true);

	// Returns canonical list of diagnostic error codes.
	static Array get_diagnostic_codes();
};

class SystemService : public AuthoringService {
public:
	virtual String get_domain() const override { return "system"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
};

void register_system_service();
