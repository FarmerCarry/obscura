/**************************************************************************/
/*  authoring_service.h                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/vector.h"
#include "core/variant/array.h"
#include "core/variant/dictionary.h"
#include "core/variant/variant.h"

#include <cstdint>

class AuthoringSession;

struct AuthoringDiagnostic {
	int op_index = -1;
	String code; // e.g. "INVALID_ARGS", "INVALID_PROPERTY_TYPE", "UNKNOWN_PROPERTY", "UNKNOWN_CLASS", "MISSING_UID", "NODE_NOT_FOUND", "IMPORT_FAILED"
	String target; // node path, resource path, or command name
	String message;
	Dictionary expected_schema; // optional JSON Schema fragment on validation error

	Dictionary to_dict() const;
};

struct AuthoringArtifact {
	String kind; // "rgb" | "depth" | "node_id_mask" | "export_bin"
	String path; // absolute or res:// path on disk

	Dictionary to_dict() const;
};

struct AuthoringOpResult {
	bool ok = true;
	Variant result; // JSON-serializable Variant (Dictionary / Array / scalar)
	Vector<AuthoringDiagnostic> diagnostics;
	Vector<AuthoringArtifact> artifacts;

	static AuthoringOpResult success(const Variant &p_result = Dictionary());
	static AuthoringOpResult failure(const String &p_code, const String &p_target, const String &p_message, const Dictionary &p_expected_schema = Dictionary());

	void add_diagnostic(const String &p_code, const String &p_target, const String &p_message, const Dictionary &p_expected_schema = Dictionary(), int p_op_index = -1);
	void add_artifact(const String &p_kind, const String &p_path);
};

struct AuthoringContext {
	String project_root; // globalized project root directory
	int current_op_index = 0;
	bool dry_run = false;
	bool atomic_batch = true;
	bool reuse_open_scene_in_place = false;
	bool defer_scene_save = false;
	AuthoringSession *session = nullptr; // open scenes, dirty state, transactional journal/rollback
};

struct CompiledPropRule {
	enum TypeTag : uint8_t {
		TYPE_ANY = 0,
		TYPE_STRING,
		TYPE_BOOLEAN,
		TYPE_INTEGER,
		TYPE_NUMBER,
		TYPE_ARRAY,
		TYPE_OBJECT,
	};

	TypeTag type = TYPE_ANY;
	bool has_enum = false;
	bool has_raw_schema = false;
	Vector<Variant> enum_values;
	Dictionary raw_schema;
};

struct CompiledCommandSchema {
	bool empty = true;
	bool additional_properties = true;
	Vector<String> required_keys;
	HashMap<String, CompiledPropRule> properties;
};

struct AuthoringCommandSpec {
	String cmd; // canonical "<domain>.<action>", e.g. "scene.patch"
	String summary;
	Dictionary args_schema; // JSON Schema object for args validation + MCP tool generation
	Dictionary result_schema; // JSON Schema object for result
	bool mutates_project = false;
	bool requires_gpu = false;

	Dictionary to_dict() const;
};

class AuthoringService {
public:
	virtual ~AuthoringService() = default;
	virtual String get_domain() const = 0; // e.g. "system", "project", "scene", "asset", "fs", "geom", "rig", "bake", "tilemap", "gridmap", "navpoly", "anim", "sim", "debug"
	virtual Vector<AuthoringCommandSpec> get_command_specs() const = 0;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) = 0;
	virtual void shutdown() {}

	// Helper to register all core services owned by daemon-core (system, project, scene/resource/script).
	static void register_all();
};

class AuthoringServiceRegistry {
public:
	// Takes ownership of p_service (allocated with memnew). Deduplicates by domain.
	static void register_service(AuthoringService *p_service);
	static void add_service(AuthoringService *p_service) { register_service(p_service); }

	static AuthoringService *find_service_for_command(const String &p_cmd);
	static AuthoringService *find_service_by_domain(const String &p_domain);
	static bool find_command_spec(const String &p_cmd, AuthoringCommandSpec &r_spec);
	static bool resolve_command(const String &p_cmd, AuthoringService **r_service, const AuthoringCommandSpec **r_spec, const CompiledCommandSchema **r_compiled = nullptr);
	static const CompiledCommandSchema *find_compiled_schema(const String &p_cmd);
	static int get_command_count();
	static Vector<AuthoringCommandSpec> get_all_command_specs();
	static Vector<AuthoringService *> get_services();

	// Calls shutdown() on all services and frees them cleanly before ObjectDB::cleanup().
	static void clear();
};

// JSON Schema builder helpers for concise command spec authoring across all services.
namespace AuthoringSchema {

Dictionary object(const Dictionary &p_properties = Dictionary(), const Array &p_required = Array(), bool p_additional_properties = true);
Dictionary string_prop(const String &p_description = String(), const Array &p_enum = Array());
Dictionary integer_prop(const String &p_description = String());
Dictionary number_prop(const String &p_description = String());
Dictionary boolean_prop(const String &p_description = String());
Dictionary array_prop(const Dictionary &p_items = Dictionary(), const String &p_description = String());
Dictionary any_prop(const String &p_description = String());
Array req(const String &p_a);
Array req(const String &p_a, const String &p_b);
Array req(const String &p_a, const String &p_b, const String &p_c);
Array req(const String &p_a, const String &p_b, const String &p_c, const String &p_d);

} // namespace AuthoringSchema
