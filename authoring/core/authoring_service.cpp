/**************************************************************************/
/*  authoring_service.cpp                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring_service.h"

#include "authoring/protocol/protocol_schema.h"
#include "authoring/services/project_service.h"
#include "authoring/services/scene_service.h"

#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/templates/hash_map.h"

Dictionary AuthoringDiagnostic::to_dict() const {
	Dictionary d;
	d["op_index"] = op_index;
	d["code"] = code;
	d["target"] = target;
	d["message"] = message;
	if (!expected_schema.is_empty()) {
		d["expected_schema"] = expected_schema;
	}
	return d;
}

Dictionary AuthoringArtifact::to_dict() const {
	Dictionary d;
	d["kind"] = kind;
	d["path"] = path;
	return d;
}

AuthoringOpResult AuthoringOpResult::success(const Variant &p_result) {
	AuthoringOpResult r;
	r.ok = true;
	r.result = p_result;
	return r;
}

AuthoringOpResult AuthoringOpResult::failure(const String &p_code, const String &p_target, const String &p_message, const Dictionary &p_expected_schema) {
	AuthoringOpResult r;
	r.ok = false;
	AuthoringDiagnostic diag;
	diag.code = p_code;
	diag.target = p_target;
	diag.message = p_message;
	diag.expected_schema = p_expected_schema;
	r.diagnostics.push_back(diag);
	return r;
}

void AuthoringOpResult::add_diagnostic(const String &p_code, const String &p_target, const String &p_message, const Dictionary &p_expected_schema, int p_op_index) {
	AuthoringDiagnostic diag;
	diag.op_index = p_op_index;
	diag.code = p_code;
	diag.target = p_target;
	diag.message = p_message;
	diag.expected_schema = p_expected_schema;
	diagnostics.push_back(diag);
}

void AuthoringOpResult::add_artifact(const String &p_kind, const String &p_path) {
	AuthoringArtifact art;
	art.kind = p_kind;
	art.path = p_path;
	artifacts.push_back(art);
}

Dictionary AuthoringCommandSpec::to_dict() const {
	Dictionary d;
	d["cmd"] = cmd;
	d["summary"] = summary;
	d["args_schema"] = args_schema;
	d["result_schema"] = result_schema;
	d["mutates_project"] = mutates_project;
	d["requires_gpu"] = requires_gpu;
	return d;
}

void AuthoringService::register_all() {
	register_system_service();
	register_project_service();
	register_scene_service();
}

namespace {

struct ServiceRegistryState {
	Mutex mutex;
	Vector<AuthoringService *> services;
	HashMap<String, AuthoringService *> cmd_map;
	HashMap<String, AuthoringCommandSpec> spec_map;
	HashMap<String, CompiledCommandSchema> compiled_map;
	HashMap<String, AuthoringService *> domain_map;
};

ServiceRegistryState &get_registry() {
	static ServiceRegistryState state;
	return state;
}

} // namespace

void AuthoringServiceRegistry::register_service(AuthoringService *p_service) {
	if (!p_service) {
		return;
	}
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);

	const String domain = p_service->get_domain();
	if (reg.domain_map.has(domain)) {
		AuthoringService *existing = reg.domain_map[domain];
		if (existing == p_service) {
			return;
		}
		// Replace existing service for same domain cleanly.
		Vector<AuthoringCommandSpec> old_specs = existing->get_command_specs();
		for (int i = 0; i < old_specs.size(); i++) {
			reg.cmd_map.erase(old_specs[i].cmd);
			reg.spec_map.erase(old_specs[i].cmd);
			reg.compiled_map.erase(old_specs[i].cmd);
		}
		reg.services.erase(existing);
		existing->shutdown();
		memdelete(existing);
	}

	reg.services.push_back(p_service);
	reg.domain_map[domain] = p_service;

	Vector<AuthoringCommandSpec> specs = p_service->get_command_specs();
	for (int i = 0; i < specs.size(); i++) {
		reg.cmd_map[specs[i].cmd] = p_service;
		reg.spec_map[specs[i].cmd] = specs[i];
		ProtocolSchema::compile_command_schema(specs[i].args_schema, reg.compiled_map[specs[i].cmd]);
	}
}

AuthoringService *AuthoringServiceRegistry::find_service_for_command(const String &p_cmd) {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	AuthoringService **svc = reg.cmd_map.getptr(p_cmd);
	if (svc) {
		return *svc;
	}
	// Fallback: match by domain prefix before first '.'
	int dot = p_cmd.find_char('.');
	if (dot > 0) {
		String domain = p_cmd.substr(0, dot);
		AuthoringService **dsvc = reg.domain_map.getptr(domain);
		if (dsvc) {
			return *dsvc;
		}
	}
	return nullptr;
}

AuthoringService *AuthoringServiceRegistry::find_service_by_domain(const String &p_domain) {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	AuthoringService **svc = reg.domain_map.getptr(p_domain);
	return svc ? *svc : nullptr;
}

bool AuthoringServiceRegistry::find_command_spec(const String &p_cmd, AuthoringCommandSpec &r_spec) {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	AuthoringCommandSpec *spec = reg.spec_map.getptr(p_cmd);
	if (!spec) {
		return false;
	}
	r_spec = *spec;
	return true;
}

bool AuthoringServiceRegistry::resolve_command(const String &p_cmd, AuthoringService **r_service, const AuthoringCommandSpec **r_spec, const CompiledCommandSchema **r_compiled) {
	if (r_service) {
		*r_service = nullptr;
	}
	if (r_spec) {
		*r_spec = nullptr;
	}
	if (r_compiled) {
		*r_compiled = nullptr;
	}
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	AuthoringService *found_svc = nullptr;
	AuthoringService **svc = reg.cmd_map.getptr(p_cmd);
	if (svc) {
		found_svc = *svc;
	} else {
		// Fallback: match by domain prefix before first '.'
		int dot = p_cmd.find_char('.');
		if (dot > 0) {
			String domain = p_cmd.substr(0, dot);
			AuthoringService **dsvc = reg.domain_map.getptr(domain);
			if (dsvc) {
				found_svc = *dsvc;
			}
		}
	}
	if (!found_svc) {
		return false;
	}
	if (r_service) {
		*r_service = found_svc;
	}
	if (r_spec) {
		*r_spec = reg.spec_map.getptr(p_cmd);
	}
	if (r_compiled) {
		*r_compiled = reg.compiled_map.getptr(p_cmd);
	}
	return true;
}

const CompiledCommandSchema *AuthoringServiceRegistry::find_compiled_schema(const String &p_cmd) {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	return reg.compiled_map.getptr(p_cmd);
}

int AuthoringServiceRegistry::get_command_count() {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	return int(reg.spec_map.size());
}

Vector<AuthoringCommandSpec> AuthoringServiceRegistry::get_all_command_specs() {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	Vector<AuthoringCommandSpec> out;
	for (int i = 0; i < reg.services.size(); i++) {
		Vector<AuthoringCommandSpec> specs = reg.services[i]->get_command_specs();
		for (int j = 0; j < specs.size(); j++) {
			out.push_back(specs[j]);
		}
	}
	return out;
}

Vector<AuthoringService *> AuthoringServiceRegistry::get_services() {
	ServiceRegistryState &reg = get_registry();
	MutexLock lock(reg.mutex);
	return reg.services;
}

void AuthoringServiceRegistry::clear() {
	{
		ServiceRegistryState &reg = get_registry();
		MutexLock lock(reg.mutex);
		for (int i = reg.services.size() - 1; i >= 0; i--) {
			AuthoringService *svc = reg.services[i];
			if (svc) {
				svc->shutdown();
				memdelete(svc);
			}
		}
		reg.services.clear();
		reg.cmd_map.clear();
		reg.spec_map.clear();
		reg.compiled_map.clear();
		reg.domain_map.clear();
	}
	ProtocolSchema::clear_caches();
}

namespace AuthoringSchema {

Dictionary object(const Dictionary &p_properties, const Array &p_required, bool p_additional_properties) {
	Dictionary d;
	d["type"] = "object";
	d["properties"] = p_properties;
	if (!p_required.is_empty()) {
		d["required"] = p_required;
	}
	d["additionalProperties"] = p_additional_properties;
	return d;
}

Dictionary string_prop(const String &p_description, const Array &p_enum) {
	Dictionary d;
	d["type"] = "string";
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	if (!p_enum.is_empty()) {
		d["enum"] = p_enum;
	}
	return d;
}

Dictionary integer_prop(const String &p_description) {
	Dictionary d;
	d["type"] = "integer";
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	return d;
}

Dictionary number_prop(const String &p_description) {
	Dictionary d;
	d["type"] = "number";
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	return d;
}

Dictionary boolean_prop(const String &p_description) {
	Dictionary d;
	d["type"] = "boolean";
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	return d;
}

Dictionary array_prop(const Dictionary &p_items, const String &p_description) {
	Dictionary d;
	d["type"] = "array";
	if (!p_items.is_empty()) {
		d["items"] = p_items;
	}
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	return d;
}

Dictionary any_prop(const String &p_description) {
	Dictionary d;
	if (!p_description.is_empty()) {
		d["description"] = p_description;
	}
	return d;
}

Array req(const String &p_a) {
	Array a;
	a.push_back(p_a);
	return a;
}

Array req(const String &p_a, const String &p_b) {
	Array a;
	a.push_back(p_a);
	a.push_back(p_b);
	return a;
}

Array req(const String &p_a, const String &p_b, const String &p_c) {
	Array a;
	a.push_back(p_a);
	a.push_back(p_b);
	a.push_back(p_c);
	return a;
}

Array req(const String &p_a, const String &p_b, const String &p_c, const String &p_d) {
	Array a;
	a.push_back(p_a);
	a.push_back(p_b);
	a.push_back(p_c);
	a.push_back(p_d);
	return a;
}

} // namespace AuthoringSchema
