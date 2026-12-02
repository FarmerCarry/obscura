/**************************************************************************/
/*  scene_service.cpp                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "scene_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/io/resource_uid.h"
#include "core/object/class_db.h"
#include "core/object/script_language.h"
#include "modules/gdscript/gdscript.h"
#include "modules/gdscript/gdscript_analyzer.h"
#include "modules/gdscript/gdscript_compiler.h"
#include "modules/gdscript/gdscript_parser.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"
#include "servers/rendering/shader_language.h"
#include "servers/rendering/shader_types.h"

Node *SceneService::resolve_node(Node *p_root, const String &p_node_path) const {
	if (!p_root) {
		return nullptr;
	}
	String clean = p_node_path.strip_edges();
	if (clean.is_empty() || clean == "." || clean == "/" || clean == p_root->get_name()) {
		return p_root;
	}
	if (clean.begins_with("./")) {
		clean = clean.substr(2);
	}
	if (clean.begins_with("/")) {
		clean = clean.substr(1);
		if (clean == p_root->get_name()) {
			return p_root;
		}
		String root_prefix = String(p_root->get_name()) + "/";
		if (clean.begins_with(root_prefix)) {
			clean = clean.substr(root_prefix.length());
		}
	}
	return p_root->get_node_or_null(NodePath(clean));
}

void SceneService::set_owner_recursive(Node *p_node, Node *p_new_owner, Node *p_old_owner) const {
	if (!p_node) {
		return;
	}
	if (p_node != p_new_owner && (p_node->get_owner() == p_old_owner || p_node->get_owner() == nullptr)) {
		p_node->set_owner(p_new_owner);
	}
	// Do not override internal owners of an instanced child scene.
	if (!p_node->get_scene_file_path().is_empty() && p_node != p_new_owner) {
		return;
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		set_owner_recursive(p_node->get_child(i), p_new_owner, p_old_owner);
	}
}

Dictionary SceneService::serialize_node_tree(Node *p_node, Node *p_root, bool p_include_properties, int p_depth, int p_max_depth) const {
	Dictionary d;
	d["name"] = String(p_node->get_name());
	d["class"] = p_node->get_class();
	d["path"] = (p_node == p_root) ? String(".") : String(p_root->get_path_to(p_node));
	if (!p_node->get_scene_file_path().is_empty() && p_node != p_root) {
		d["scene_file_path"] = p_node->get_scene_file_path();
	}

	Ref<Script> scr = p_node->get_script();
	if (scr.is_valid() && !scr->get_path().is_empty()) {
		d["script"] = scr->get_path();
	}

	List<Node::GroupInfo> groups;
	p_node->get_groups(&groups);
	Array grp_arr;
	for (const Node::GroupInfo &gi : groups) {
		if (gi.persistent) {
			grp_arr.push_back(String(gi.name));
		}
	}
	if (!grp_arr.is_empty()) {
		d["groups"] = grp_arr;
	}

	if (p_include_properties) {
		Dictionary props_d;
		List<PropertyInfo> plist;
		p_node->get_property_list(&plist);
		for (const PropertyInfo &pi : plist) {
			if (!(pi.usage & PROPERTY_USAGE_STORAGE)) {
				continue;
			}
			if (pi.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP | PROPERTY_USAGE_CATEGORY)) {
				continue;
			}
			if (pi.name == "script" || pi.name == "owner" || pi.name == "name") {
				continue;
			}
			Variant val = p_node->get(pi.name);
			bool valid = false;
			Variant def = ClassDB::class_get_default_property_value(p_node->get_class_name(), pi.name, &valid);
			if (valid && val == def) {
				continue;
			}
			props_d[pi.name] = ProtocolSchema::to_json_compatible(val);
		}
		d["properties"] = props_d;
	}

	// Persistent outgoing signal connections.
	List<Object::Connection> conns;
	p_node->get_all_signal_connections(&conns);
	Array conn_arr;
	for (const Object::Connection &c : conns) {
		if (!(c.flags & Object::CONNECT_PERSIST)) {
			continue;
		}
		Object *target_obj = c.callable.get_object();
		Node *target_node = Object::cast_to<Node>(target_obj);
		if (!target_node) {
			continue;
		}
		Dictionary cd;
		cd["signal"] = String(c.signal.get_name());
		cd["target"] = (target_node == p_root) ? String(".") : String(p_root->get_path_to(target_node));
		cd["method"] = String(c.callable.get_method());
		cd["flags"] = int64_t(c.flags);
		conn_arr.push_back(cd);
	}
	if (!conn_arr.is_empty()) {
		d["connections"] = conn_arr;
	}

	Array children;
	if (p_max_depth < 0 || p_depth < p_max_depth) {
		for (int i = 0; i < p_node->get_child_count(); i++) {
			children.push_back(serialize_node_tree(p_node->get_child(i), p_root, p_include_properties, p_depth + 1, p_max_depth));
		}
	}
	d["children"] = children;
	return d;
}

Error SceneService::save_scene_node(Node *p_root, const String &p_res_path, AuthoringContext &p_ctx, String &r_err) const {
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(p_res_path) : p_res_path;
	String parent_dir = abs_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
		Error mk_err = DirAccess::make_dir_recursive_absolute(parent_dir);
		if (mk_err != OK) {
			r_err = vformat("Failed to create directory '%s' (err %d).", parent_dir, int(mk_err));
			return mk_err;
		}
	}

	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(p_res_path);
		p_ctx.session->transaction().record_resource_cache_touch(p_res_path);
	}

	Ref<PackedScene> packed;
	packed.instantiate();
	Error pack_err = packed->pack(p_root);
	if (pack_err != OK) {
		r_err = vformat("PackedScene::pack failed for '%s' (err %d).", p_res_path, int(pack_err));
		return pack_err;
	}

	Error save_err = ResourceSaver::save(packed, p_res_path);
	if (save_err != OK) {
		r_err = vformat("ResourceSaver::save failed for '%s' (err %d).", p_res_path, int(save_err));
		return save_err;
	}
	return OK;
}

Vector<AuthoringCommandSpec> SceneService::get_command_specs() const {
	Vector<AuthoringCommandSpec> specs;

	// scene.*
	{
		AuthoringCommandSpec s;
		s.cmd = "scene.create";
		s.summary = "Create a new PackedScene (.tscn) with a typed root node and optional initial properties.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Target scene path (e.g. 'res://scenes/main.tscn')");
		props["root_class"] = AuthoringSchema::string_prop("Root node ClassDB class (default 'Node3D')");
		props["root_type"] = AuthoringSchema::string_prop("Alias for root_class");
		props["root_name"] = AuthoringSchema::string_prop("Root node name (defaults to file basename)");
		props["properties"] = AuthoringSchema::object(Dictionary(), Array(), true);
		props["script"] = AuthoringSchema::string_prop("Optional script res:// path to attach to root");
		props["overwrite"] = AuthoringSchema::boolean_prop("Overwrite existing scene if present (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "scene.open";
		s.summary = "Open a .tscn scene into the active AuthoringSession cache.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Scene res:// path");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "scene.inspect";
		s.summary = "Inspect a scene's node hierarchy, classes, scripts, groups, connections, and non-default properties.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Scene res:// path");
		props["node_path"] = AuthoringSchema::string_prop("Optional root subtree node path (default '.')");
		props["include_properties"] = AuthoringSchema::boolean_prop("Include non-default storage properties (default true)");
		props["max_depth"] = AuthoringSchema::integer_prop("Optional recursion depth limit (-1 for unlimited)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "scene.patch";
		s.summary = "Atomically apply scene graph mutations (add_node, instantiate_scene, remove_node, reparent_node, set_properties, connect_signal, disconnect_signal, add_to_group) with strict ClassDB property validation.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Target scene res:// path");
		props["ops"] = AuthoringSchema::array_prop(AuthoringSchema::object(), "Ordered list of patch ops ({op:'add_node'|'instantiate_scene'|'remove_node'|'reparent_node'|'set_properties'|'connect_signal'|'disconnect_signal'|'add_to_group', ...})");
		props["save"] = AuthoringSchema::boolean_prop("Save patched scene to disk immediately (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path", "ops"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "scene.save";
		s.summary = "Save an open scene from AuthoringSession to disk (.tscn).";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Scene res:// path");
		props["save_as"] = AuthoringSchema::string_prop("Optional destination path");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	// resource.*
	{
		AuthoringCommandSpec s;
		s.cmd = "resource.create";
		s.summary = "Create a typed Godot Resource (.tres/.res) with strict ClassDB property validation.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Target resource path (e.g. 'res://materials/red.tres')");
		props["class"] = AuthoringSchema::string_prop("Resource ClassDB class (e.g. 'StandardMaterial3D', 'BoxMesh')");
		props["type"] = AuthoringSchema::string_prop("Alias for class");
		props["properties"] = AuthoringSchema::object(Dictionary(), Array(), true);
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "resource.patch";
		s.summary = "Patch properties on an existing Resource (.tres/.res) with strict ClassDB validation and save.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Resource res:// path");
		props["properties"] = AuthoringSchema::object(Dictionary(), Array(), true);
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path", "properties"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "resource.inspect";
		s.summary = "Inspect an existing Resource's class, UID, and storage properties as JSON.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Resource res:// or uid:// path");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}

	// script.*
	{
		AuthoringCommandSpec s;
		s.cmd = "script.create";
		s.summary = "Create a .gd or .gdshader source file and optionally compile-validate it.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Target script/shader res:// path");
		props["content"] = AuthoringSchema::string_prop("Full source code text");
		props["source"] = AuthoringSchema::string_prop("Alias for content");
		props["validate"] = AuthoringSchema::boolean_prop("Run compiler validation after writing (default false)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "script.patch";
		s.summary = "Patch an existing .gd or .gdshader source file via full replacement, text edits, or append.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Script/shader res:// path");
		props["content"] = AuthoringSchema::string_prop("Full replacement source code");
		props["edits"] = AuthoringSchema::array_prop(AuthoringSchema::object(), "List of {old_text, new_text} replacements");
		props["append"] = AuthoringSchema::string_prop("Text to append to the file");
		props["validate"] = AuthoringSchema::boolean_prop("Run compiler validation after patching (default false)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "script.validate";
		s.summary = "Compile-validate a .gd script (GDScriptParser/Analyzer/Compiler) or .gdshader (ShaderLanguage) returning structured diagnostics with file:line.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Script or shader res:// path");
		props["content"] = AuthoringSchema::string_prop("Optional inline source code to validate instead of reading from disk");
		props["language"] = AuthoringSchema::string_prop("Optional language override ('gdscript' or 'gdshader')");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult SceneService::cmd_scene_create(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "scene.create.path", "'path' is required.");
	}
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(path) : path;
	bool overwrite = p_args.has("overwrite") ? bool(p_args["overwrite"]) : true;
	if (!overwrite && FileAccess::exists(abs_path)) {
		return AuthoringOpResult::failure("IO_ERROR", path, vformat("Scene '%s' already exists and overwrite=false.", path));
	}

	String root_class = p_args.has("root_class") ? String(p_args["root_class"]) : String(p_args.get("root_type", "Node3D"));
	if (!ClassDB::class_exists(StringName(root_class)) || !ClassDB::can_instantiate(StringName(root_class))) {
		return AuthoringOpResult::failure("UNKNOWN_CLASS", root_class, vformat("Root class '%s' does not exist or cannot be instantiated.", root_class));
	}

	Variant inst = ClassDB::instantiate(StringName(root_class));
	Node *root = Object::cast_to<Node>(inst.get_validated_object());
	if (!root) {
		Object *raw = inst.get_validated_object();
		if (raw) {
			memdelete(raw);
		}
		return AuthoringOpResult::failure("INVALID_ARGS", root_class, vformat("Class '%s' is not a Node subclass.", root_class));
	}

	String root_name = p_args.get("root_name", "");
	if (root_name.is_empty()) {
		root_name = path.get_file().get_basename().to_pascal_case();
		if (root_name.is_empty()) {
			root_name = root_class;
		}
	}
	root->set_name(root_name);

	if (p_args.has("script") && !String(p_args["script"]).is_empty()) {
		String scr_path = String(p_args["script"]);
		Variant scr_val;
		AuthoringDiagnostic err;
		if (!ProtocolSchema::validate_and_convert_property(StringName(root_class), "script", scr_path, scr_val, err, root)) {
			memdelete(root);
			return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
		}
		root->set_script(scr_val);
	}

	if (p_args.has("properties") && p_args["properties"].get_type() == Variant::DICTIONARY) {
		Dictionary props = p_args["properties"];
		Array keys = props.keys();
		for (int i = 0; i < keys.size(); i++) {
			String pname = keys[i];
			Variant converted;
			AuthoringDiagnostic err;
			if (!ProtocolSchema::validate_and_convert_property(root->get_class_name(), pname, props[pname], converted, err, root)) {
				memdelete(root);
				return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
			}
			root->set(StringName(pname), converted);
		}
	}

	String save_err_msg;
	Error err = save_scene_node(root, path, p_ctx, save_err_msg);
	if (err != OK) {
		memdelete(root);
		return AuthoringOpResult::failure("IO_ERROR", path, save_err_msg);
	}

	if (p_ctx.session) {
		p_ctx.session->set_open_scene(path, root, false);
	} else {
		memdelete(root);
	}

	Dictionary res;
	res["path"] = path;
	res["root_name"] = root_name;
	res["root_class"] = root_class;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_scene_open(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	if (!ResourceLoader::exists(path)) {
		return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Scene '%s' not found.", path));
	}
	Ref<PackedScene> packed = ResourceLoader::load(path, "PackedScene", ResourceFormatLoader::CACHE_MODE_REPLACE);
	if (packed.is_null()) {
		return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Failed to load PackedScene '%s'.", path));
	}
	Node *root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	if (!root) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", path, vformat("Failed to instantiate PackedScene '%s'.", path));
	}

	Dictionary res;
	res["path"] = path;
	res["root_name"] = String(root->get_name());
	res["root_class"] = root->get_class();
	res["child_count"] = root->get_child_count();

	if (p_ctx.session) {
		p_ctx.session->set_open_scene(path, root, false);
	} else {
		memdelete(root);
	}
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_scene_inspect(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	bool include_props = p_args.has("include_properties") ? bool(p_args["include_properties"]) : true;
	int max_depth = p_args.has("max_depth") ? int(p_args["max_depth"]) : -1;
	String sub_node_path = p_args.get("node_path", ".");

	Node *root = p_ctx.session ? p_ctx.session->get_open_scene(path) : nullptr;
	bool temp_owned = false;
	if (!root) {
		if (!ResourceLoader::exists(path)) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Scene '%s' not found.", path));
		}
		Ref<PackedScene> packed = ResourceLoader::load(path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (packed.is_null()) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Failed to load scene '%s'.", path));
		}
		root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
		if (!root) {
			return AuthoringOpResult::failure("INTERNAL_ERROR", path, vformat("Failed to instantiate scene '%s'.", path));
		}
		temp_owned = true;
	}

	Node *target = resolve_node(root, sub_node_path);
	if (!target) {
		if (temp_owned) {
			memdelete(root);
		}
		return AuthoringOpResult::failure("NODE_NOT_FOUND", sub_node_path, vformat("Node '%s' not found in scene '%s'.", sub_node_path, path));
	}

	Dictionary res;
	res["path"] = path;
	res["tree"] = serialize_node_tree(target, root, include_props, 0, max_depth);

	if (temp_owned) {
		memdelete(root);
	}
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_scene_patch(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	bool save_after = p_args.has("save") ? bool(p_args["save"]) : true;
	Array ops = p_args.get("ops", Array());

	// In atomic batches, reuse open scenes in place (rollback closes all open scenes and restores disk bytes).
	// In non-atomic mode, load a fresh working copy so failed sub-ops leave zero dirty state.
	Node *root = nullptr;
	bool owns_root = true;
	Node *existing_open = p_ctx.session ? p_ctx.session->get_open_scene(path) : nullptr;
	if (p_ctx.reuse_open_scene_in_place && existing_open) {
		root = existing_open;
		owns_root = false;
		if (p_ctx.session) {
			p_ctx.session->transaction().record_file_mutation(path);
			p_ctx.session->transaction().record_resource_cache_touch(path);
		}
	} else if (p_ctx.reuse_open_scene_in_place) {
		if (!ResourceLoader::exists(path)) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Scene '%s' not found.", path));
		}
		if (p_ctx.session) {
			p_ctx.session->transaction().record_file_mutation(path);
			p_ctx.session->transaction().record_resource_cache_touch(path);
		}
		Ref<PackedScene> packed = ResourceLoader::load(path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (packed.is_null()) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Failed to load scene '%s'.", path));
		}
		root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	} else if (existing_open && p_ctx.session->is_scene_dirty(path)) {
		Ref<PackedScene> tmp;
		tmp.instantiate();
		tmp->pack(existing_open);
		root = tmp->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	} else {
		if (!ResourceLoader::exists(path)) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Scene '%s' not found.", path));
		}
		Ref<PackedScene> packed = ResourceLoader::load(path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (packed.is_null()) {
			return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Failed to load scene '%s'.", path));
		}
		root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	}
	if (!root) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", path, vformat("Failed to instantiate scene '%s'.", path));
	}

	auto cleanup_root = [&]() {
		if (owns_root && root) {
			memdelete(root);
			root = nullptr;
		}
	};

	Array applied;
	for (int i = 0; i < ops.size(); i++) {
		if (ops[i].get_type() != Variant::DICTIONARY) {
			cleanup_root();
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d]", i), "Each scene.patch op must be an object.");
		}
		Dictionary op = ops[i];
		String kind = op.has("op") ? String(op["op"]) : String(op.get("action", ""));
		if (kind.is_empty()) {
			cleanup_root();
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d].op", i), "Patch op missing 'op' name.");
		}

		if (kind == "add_node") {
			String parent_path = op.get("parent", ".");
			String node_class = op.has("class") ? String(op["class"]) : String(op.get("type", ""));
			String node_name = op.get("name", "");
			if (node_class.is_empty()) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d].class", i), "add_node requires 'class'.");
			}
			if (!ClassDB::class_exists(StringName(node_class)) || !ClassDB::can_instantiate(StringName(node_class))) {
				cleanup_root();
				return AuthoringOpResult::failure("UNKNOWN_CLASS", node_class, vformat("Unknown or non-instantiable Node class '%s'.", node_class));
			}
			Node *parent = resolve_node(root, parent_path);
			if (!parent) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", parent_path, vformat("Parent node '%s' not found.", parent_path));
			}
			Variant inst = ClassDB::instantiate(StringName(node_class));
			Node *child = Object::cast_to<Node>(inst.get_validated_object());
			if (!child) {
				Object *raw = inst.get_validated_object();
				if (raw) {
					memdelete(raw);
				}
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", node_class, vformat("Class '%s' is not a Node subclass.", node_class));
			}
			if (!node_name.is_empty()) {
				child->set_name(node_name);
			}
			parent->add_child(child, true);
			child->set_owner(root);

			if (op.has("script") && !String(op["script"]).is_empty()) {
				Variant scr_val;
				AuthoringDiagnostic err;
				if (!ProtocolSchema::validate_and_convert_property(child->get_class_name(), "script", op["script"], scr_val, err, child)) {
					cleanup_root();
					return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
				}
				child->set_script(scr_val);
			}
			if (op.has("properties") && op["properties"].get_type() == Variant::DICTIONARY) {
				Dictionary props = op["properties"];
				Array pkeys = props.keys();
				for (int p = 0; p < pkeys.size(); p++) {
					String pname = pkeys[p];
					Variant converted;
					AuthoringDiagnostic err;
					if (!ProtocolSchema::validate_and_convert_property(child->get_class_name(), pname, props[pname], converted, err, child)) {
						cleanup_root();
						return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
					}
					child->set(StringName(pname), converted);
				}
			}
			if (op.has("groups") && op["groups"].get_type() == Variant::ARRAY) {
				Array grps = op["groups"];
				for (int g = 0; g < grps.size(); g++) {
					child->add_to_group(StringName(String(grps[g])), true);
				}
			}
			Dictionary info;
			info["op"] = "add_node";
			info["path"] = String(root->get_path_to(child));
			info["class"] = child->get_class();
			applied.push_back(info);

		} else if (kind == "instantiate_scene") {
			String parent_path = op.get("parent", ".");
			String scene_path = op.has("scene") ? String(op["scene"]) : String(op.get("scene_path", ""));
			if (scene_path.is_empty()) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d].scene", i), "instantiate_scene requires 'scene' path.");
			}
			if (scene_path.begins_with("uid://")) {
				ResourceUID::ID uid = ResourceUID::get_singleton()->text_to_id(scene_path);
				if (uid == ResourceUID::INVALID_ID || !ResourceUID::get_singleton()->has_id(uid)) {
					cleanup_root();
					return AuthoringOpResult::failure("MISSING_UID", scene_path, vformat("Unresolved scene UID '%s'.", scene_path));
				}
				scene_path = ResourceUID::get_singleton()->get_id_path(uid);
			} else if (p_ctx.session) {
				scene_path = p_ctx.session->to_res_path(scene_path);
			}
			Node *parent = resolve_node(root, parent_path);
			if (!parent) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", parent_path, vformat("Parent node '%s' not found.", parent_path));
			}
			Ref<PackedScene> child_packed = ResourceLoader::load(scene_path, "PackedScene");
			if (child_packed.is_null()) {
				cleanup_root();
				return AuthoringOpResult::failure("SCENE_NOT_FOUND", scene_path, vformat("Failed to load child scene '%s'.", scene_path));
			}
			Node *inst = child_packed->instantiate(PackedScene::GEN_EDIT_STATE_INSTANCE);
			if (!inst) {
				cleanup_root();
				return AuthoringOpResult::failure("INTERNAL_ERROR", scene_path, vformat("Failed to instantiate child scene '%s'.", scene_path));
			}
			String node_name = op.get("name", "");
			if (!node_name.is_empty()) {
				inst->set_name(node_name);
			}
			parent->add_child(inst, true);
			inst->set_owner(root);

			if (op.has("properties") && op["properties"].get_type() == Variant::DICTIONARY) {
				Dictionary props = op["properties"];
				Array pkeys = props.keys();
				for (int p = 0; p < pkeys.size(); p++) {
					String pname = pkeys[p];
					Variant converted;
					AuthoringDiagnostic err;
					if (!ProtocolSchema::validate_and_convert_property(inst->get_class_name(), pname, props[pname], converted, err, inst)) {
						cleanup_root();
						return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
					}
					inst->set(StringName(pname), converted);
				}
			}

			Dictionary info;
			info["op"] = "instantiate_scene";
			info["path"] = String(root->get_path_to(inst));
			info["scene"] = scene_path;
			applied.push_back(info);

		} else if (kind == "remove_node") {
			String node_path = op.has("node") ? String(op["node"]) : String(op.get("path", ""));
			Node *target = resolve_node(root, node_path);
			if (!target) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Node '%s' not found.", node_path));
			}
			if (target == root) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", node_path, "Cannot remove root node of scene.");
			}
			if (target->get_parent()) {
				target->get_parent()->remove_child(target);
			}
			memdelete(target);
			Dictionary info;
			info["op"] = "remove_node";
			info["node"] = node_path;
			applied.push_back(info);

		} else if (kind == "reparent_node") {
			String node_path = op.has("node") ? String(op["node"]) : String(op.get("path", ""));
			String new_parent_path = op.has("new_parent") ? String(op["new_parent"]) : String(op.get("parent", ""));
			Node *target = resolve_node(root, node_path);
			if (!target || target == root) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Node '%s' not found or is root.", node_path));
			}
			Node *new_parent = resolve_node(root, new_parent_path);
			if (!new_parent) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", new_parent_path, vformat("New parent '%s' not found.", new_parent_path));
			}
			if (target == new_parent || target->is_ancestor_of(new_parent)) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", new_parent_path, "Cannot reparent a node under itself or its descendant.");
			}
			if (target->get_parent()) {
				target->get_parent()->remove_child(target);
			}
			new_parent->add_child(target, true);
			set_owner_recursive(target, root, root);
			Dictionary info;
			info["op"] = "reparent_node";
			info["path"] = String(root->get_path_to(target));
			applied.push_back(info);

		} else if (kind == "set_properties") {
			String node_path = op.has("node") ? String(op["node"]) : String(op.get("path", "."));
			Node *target = resolve_node(root, node_path);
			if (!target) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Node '%s' not found.", node_path));
			}
			if (!op.has("properties") || op["properties"].get_type() != Variant::DICTIONARY) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d].properties", i), "set_properties requires 'properties' object.");
			}
			Dictionary props = op["properties"];
			Array pkeys = props.keys();
			Array set_names;
			// Apply script first if present so script-exported properties become visible on target!
			if (props.has("script")) {
				Variant scr_val;
				AuthoringDiagnostic err;
				if (!ProtocolSchema::validate_and_convert_property(target->get_class_name(), "script", props["script"], scr_val, err, target)) {
					cleanup_root();
					return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
				}
				target->set_script(scr_val);
				set_names.push_back("script");
			}
			for (int p = 0; p < pkeys.size(); p++) {
				String pname = pkeys[p];
				if (pname == "script") {
					continue;
				}
				Variant converted;
				AuthoringDiagnostic err;
				if (!ProtocolSchema::validate_and_convert_property(target->get_class_name(), pname, props[pname], converted, err, target)) {
					cleanup_root();
					return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
				}
				target->set(StringName(pname), converted);
				set_names.push_back(pname);
			}
			Dictionary info;
			info["op"] = "set_properties";
			info["node"] = node_path;
			info["properties"] = set_names;
			applied.push_back(info);

		} else if (kind == "connect_signal") {
			String from_path = op.has("from") ? String(op["from"]) : String(op.get("source", "."));
			String to_path = op.has("to") ? String(op["to"]) : String(op.get("target", "."));
			String sig = op.get("signal", "");
			String method = op.get("method", "");
			if (sig.is_empty() || method.is_empty()) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d]", i), "connect_signal requires 'signal' and 'method'.");
			}
			Node *from_node = resolve_node(root, from_path);
			Node *to_node = resolve_node(root, to_path);
			if (!from_node) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", from_path, vformat("Source node '%s' not found.", from_path));
			}
			if (!to_node) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", to_path, vformat("Target node '%s' not found.", to_path));
			}
			if (!from_node->has_signal(StringName(sig))) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", sig, vformat("Node '%s' (%s) has no signal '%s'.", from_path, from_node->get_class(), sig));
			}
			uint32_t flags = Object::CONNECT_PERSIST | uint32_t(int64_t(op.get("flags", 0)));
			Callable cb(to_node, StringName(method));
			if (!from_node->is_connected(StringName(sig), cb)) {
				Error cerr = from_node->connect(StringName(sig), cb, flags);
				if (cerr != OK) {
					cleanup_root();
					return AuthoringOpResult::failure("INTERNAL_ERROR", sig, vformat("Failed to connect signal '%s' (err %d).", sig, int(cerr)));
				}
			}
			Dictionary info;
			info["op"] = "connect_signal";
			info["from"] = from_path;
			info["signal"] = sig;
			info["to"] = to_path;
			info["method"] = method;
			applied.push_back(info);

		} else if (kind == "disconnect_signal") {
			String from_path = op.has("from") ? String(op["from"]) : String(op.get("source", "."));
			String to_path = op.has("to") ? String(op["to"]) : String(op.get("target", "."));
			String sig = op.get("signal", "");
			String method = op.get("method", "");
			Node *from_node = resolve_node(root, from_path);
			Node *to_node = resolve_node(root, to_path);
			if (!from_node) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", from_path, vformat("Source node '%s' not found.", from_path));
			}
			if (!to_node) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", to_path, vformat("Target node '%s' not found.", to_path));
			}
			Callable cb(to_node, StringName(method));
			if (from_node->is_connected(StringName(sig), cb)) {
				from_node->disconnect(StringName(sig), cb);
			}
			Dictionary info;
			info["op"] = "disconnect_signal";
			info["signal"] = sig;
			applied.push_back(info);

		} else if (kind == "add_to_group") {
			String node_path = op.has("node") ? String(op["node"]) : String(op.get("path", "."));
			String group = op.get("group", "");
			if (group.is_empty()) {
				cleanup_root();
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("ops[%d].group", i), "add_to_group requires 'group'.");
			}
			Node *target = resolve_node(root, node_path);
			if (!target) {
				cleanup_root();
				return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Node '%s' not found.", node_path));
			}
			bool persistent = op.has("persistent") ? bool(op["persistent"]) : true;
			target->add_to_group(StringName(group), persistent);
			Dictionary info;
			info["op"] = "add_to_group";
			info["node"] = node_path;
			info["group"] = group;
			applied.push_back(info);

		} else {
			cleanup_root();
			return AuthoringOpResult::failure("INVALID_ARGS", kind, vformat("Unknown scene.patch op '%s'.", kind));
		}
	}

	if (save_after && !p_ctx.defer_scene_save) {
		String save_err_msg;
		Error err = save_scene_node(root, path, p_ctx, save_err_msg);
		if (err != OK) {
			cleanup_root();
			return AuthoringOpResult::failure("IO_ERROR", path, save_err_msg);
		}
	}

	if (p_ctx.session) {
		const bool mark_dirty = (!save_after) || p_ctx.defer_scene_save;
		p_ctx.session->set_open_scene(path, root, mark_dirty);
	} else {
		cleanup_root();
	}

	Dictionary res;
	res["path"] = path;
	res["saved"] = save_after;
	res["applied_count"] = applied.size();
	res["applied"] = applied;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_scene_save(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	String save_as = p_args.get("save_as", "");
	if (save_as.is_empty()) {
		save_as = path;
	} else if (p_ctx.session) {
		save_as = p_ctx.session->to_res_path(save_as);
	}

	Node *root = p_ctx.session ? p_ctx.session->get_open_scene(path) : nullptr;
	if (!root) {
		return AuthoringOpResult::failure("SCENE_NOT_FOUND", path, vformat("Scene '%s' is not open in the current session.", path));
	}

	String err_msg;
	Error err = save_scene_node(root, save_as, p_ctx, err_msg);
	if (err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", save_as, err_msg);
	}
	if (p_ctx.session) {
		p_ctx.session->mark_scene_dirty(path, false);
	}

	Dictionary res;
	res["path"] = save_as;
	res["saved"] = true;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_resource_create(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	String cls = p_args.has("class") ? String(p_args["class"]) : String(p_args.get("type", ""));
	if (cls.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "resource.create.class", "'class' is required.");
	}
	if (!ClassDB::class_exists(StringName(cls)) || !ClassDB::can_instantiate(StringName(cls))) {
		return AuthoringOpResult::failure("UNKNOWN_CLASS", cls, vformat("Class '%s' does not exist or cannot be instantiated.", cls));
	}

	Variant inst = ClassDB::instantiate(StringName(cls));
	Ref<Resource> res = inst;
	if (res.is_null()) {
		Object *raw = inst.get_validated_object();
		if (raw) {
			memdelete(raw);
		}
		return AuthoringOpResult::failure("INVALID_ARGS", cls, vformat("Class '%s' is not a Resource subclass.", cls));
	}

	if (p_args.has("properties") && p_args["properties"].get_type() == Variant::DICTIONARY) {
		Dictionary props = p_args["properties"];
		Array pkeys = props.keys();
		for (int i = 0; i < pkeys.size(); i++) {
			String pname = pkeys[i];
			Variant converted;
			AuthoringDiagnostic err;
			if (!ProtocolSchema::validate_and_convert_property(res->get_class_name(), pname, props[pname], converted, err, res.ptr())) {
				return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
			}
			res->set(StringName(pname), converted);
		}
	}

	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(path) : path;
	String parent_dir = abs_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
		DirAccess::make_dir_recursive_absolute(parent_dir);
	}
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(path);
		p_ctx.session->transaction().record_resource_cache_touch(path);
	}

	Error serr = ResourceSaver::save(res, path);
	if (serr != OK) {
		return AuthoringOpResult::failure("IO_ERROR", path, vformat("Failed to save Resource '%s' (err %d).", path, int(serr)));
	}

	Dictionary out;
	out["path"] = path;
	out["class"] = res->get_class();
	return AuthoringOpResult::success(out);
}

AuthoringOpResult SceneService::cmd_resource_patch(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	if (!ResourceLoader::exists(path)) {
		return AuthoringOpResult::failure("RESOURCE_NOT_FOUND", path, vformat("Resource '%s' not found.", path));
	}
	Ref<Resource> res = ResourceLoader::load(path, "", ResourceFormatLoader::CACHE_MODE_IGNORE);
	if (res.is_null()) {
		return AuthoringOpResult::failure("RESOURCE_NOT_FOUND", path, vformat("Failed to load Resource '%s'.", path));
	}

	Dictionary props = p_args.get("properties", Dictionary());
	Array pkeys = props.keys();
	Array updated;
	for (int i = 0; i < pkeys.size(); i++) {
		String pname = pkeys[i];
		Variant converted;
		AuthoringDiagnostic err;
		if (!ProtocolSchema::validate_and_convert_property(res->get_class_name(), pname, props[pname], converted, err, res.ptr())) {
			return AuthoringOpResult::failure(err.code, err.target, err.message, err.expected_schema);
		}
		res->set(StringName(pname), converted);
		updated.push_back(pname);
	}

	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(path);
		p_ctx.session->transaction().record_resource_cache_touch(path);
	}
	Error serr = ResourceSaver::save(res, path);
	if (serr != OK) {
		return AuthoringOpResult::failure("IO_ERROR", path, vformat("Failed to save Resource '%s' (err %d).", path, int(serr)));
	}

	Dictionary out;
	out["path"] = path;
	out["class"] = res->get_class();
	out["updated"] = updated;
	return AuthoringOpResult::success(out);
}

AuthoringOpResult SceneService::cmd_resource_inspect(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (path.begins_with("uid://")) {
		ResourceUID::ID uid = ResourceUID::get_singleton()->text_to_id(path);
		if (uid == ResourceUID::INVALID_ID || !ResourceUID::get_singleton()->has_id(uid)) {
			return AuthoringOpResult::failure("MISSING_UID", path, vformat("Unresolved ResourceUID '%s'.", path));
		}
		path = ResourceUID::get_singleton()->get_id_path(uid);
	} else if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}

	if (!ResourceLoader::exists(path)) {
		return AuthoringOpResult::failure("RESOURCE_NOT_FOUND", path, vformat("Resource '%s' not found.", path));
	}
	Ref<Resource> res = ResourceLoader::load(path, "", ResourceFormatLoader::CACHE_MODE_IGNORE);
	if (res.is_null()) {
		return AuthoringOpResult::failure("RESOURCE_NOT_FOUND", path, vformat("Failed to load Resource '%s'.", path));
	}

	Dictionary props_d;
	List<PropertyInfo> plist;
	res->get_property_list(&plist);
	for (const PropertyInfo &pi : plist) {
		if (!(pi.usage & PROPERTY_USAGE_STORAGE)) {
			continue;
		}
		if (pi.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP | PROPERTY_USAGE_CATEGORY)) {
			continue;
		}
		props_d[pi.name] = ProtocolSchema::to_json_compatible(res->get(pi.name));
	}

	Dictionary out;
	out["path"] = path;
	out["class"] = res->get_class();
	ResourceUID::ID uid = ResourceLoader::get_resource_uid(path);
	if (uid != ResourceUID::INVALID_ID) {
		out["uid"] = ResourceUID::get_singleton()->id_to_text(uid);
	}
	out["properties"] = props_d;
	return AuthoringOpResult::success(out);
}

AuthoringOpResult SceneService::cmd_script_create(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	String content = p_args.has("content") ? String(p_args["content"]) : String(p_args.get("source", ""));
	bool do_validate = bool(p_args.get("validate", false));

	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(path) : path;
	String parent_dir = abs_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
		DirAccess::make_dir_recursive_absolute(parent_dir);
	}
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(path);
		p_ctx.session->transaction().record_resource_cache_touch(path);
	}

	Error ferr = OK;
	Ref<FileAccess> f = FileAccess::open(abs_path, FileAccess::WRITE, &ferr);
	if (ferr != OK || f.is_null()) {
		return AuthoringOpResult::failure("IO_ERROR", path, vformat("Failed to open '%s' for writing (err %d).", path, int(ferr)));
	}
	f->store_string(content);
	f->close();

	if (do_validate) {
		Dictionary vargs;
		vargs["path"] = path;
		vargs["content"] = content;
		AuthoringOpResult vres = cmd_script_validate(vargs, p_ctx);
		if (!vres.ok) {
			return vres;
		}
	}

	Dictionary out;
	out["path"] = path;
	out["bytes"] = content.utf8().length();
	return AuthoringOpResult::success(out);
}

AuthoringOpResult SceneService::cmd_script_patch(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(path) : path;
	if (!FileAccess::exists(abs_path)) {
		return AuthoringOpResult::failure("FILE_NOT_FOUND", path, vformat("Script file '%s' not found.", path));
	}

	String content = FileAccess::get_file_as_string(abs_path);
	if (p_args.has("content")) {
		content = String(p_args["content"]);
	} else if (p_args.has("edits") && p_args["edits"].get_type() == Variant::ARRAY) {
		Array edits = p_args["edits"];
		for (int i = 0; i < edits.size(); i++) {
			if (edits[i].get_type() != Variant::DICTIONARY) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("edits[%d]", i), "Each edit must be an object with 'old_text' and 'new_text'.");
			}
			Dictionary ed = edits[i];
			String old_text = ed.get("old_text", "");
			String new_text = ed.get("new_text", "");
			if (old_text.is_empty() || !content.contains(old_text)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("edits[%d].old_text", i), "old_text not found in script.");
			}
			content = content.replace_first(old_text, new_text);
		}
	} else if (p_args.has("append")) {
		content += String(p_args["append"]);
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "script.patch", "Provide 'content', 'edits', or 'append'.");
	}

	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(path);
		p_ctx.session->transaction().record_resource_cache_touch(path);
	}

	Error ferr = OK;
	Ref<FileAccess> f = FileAccess::open(abs_path, FileAccess::WRITE, &ferr);
	if (ferr != OK || f.is_null()) {
		return AuthoringOpResult::failure("IO_ERROR", path, vformat("Failed to write '%s' (err %d).", path, int(ferr)));
	}
	f->store_string(content);
	f->close();

	if (bool(p_args.get("validate", false))) {
		Dictionary vargs;
		vargs["path"] = path;
		vargs["content"] = content;
		AuthoringOpResult vres = cmd_script_validate(vargs, p_ctx);
		if (!vres.ok) {
			return vres;
		}
	}

	Dictionary out;
	out["path"] = path;
	out["bytes"] = content.utf8().length();
	return AuthoringOpResult::success(out);
}

AuthoringOpResult SceneService::validate_gdscript(const String &p_path, const String &p_source) const {
	GDScriptParser parser;
	Error parse_err = parser.parse(p_source, p_path, false);

	AuthoringOpResult out;
	Array errors_arr;
	Array warnings_arr;

	if (parse_err != OK || !parser.get_errors().is_empty()) {
		out.ok = false;
		for (const GDScriptParser::ParserError &E : parser.get_errors()) {
			String target = vformat("%s:%d", p_path, E.start_line);
			out.add_diagnostic("GDSCRIPT_COMPILE_ERROR", target, E.message);
			Dictionary ed;
			ed["line"] = E.start_line;
			ed["column"] = E.start_column;
			ed["message"] = E.message;
			ed["stage"] = "parse";
			errors_arr.push_back(ed);
		}
		Dictionary res;
		res["path"] = p_path;
		res["language"] = "gdscript";
		res["valid"] = false;
		res["errors"] = errors_arr;
		out.result = res;
		return out;
	}

	GDScriptAnalyzer analyzer(&parser);
	Error analyze_err = analyzer.analyze();
	if (analyze_err != OK || !parser.get_errors().is_empty()) {
		out.ok = false;
		for (const GDScriptParser::ParserError &E : parser.get_errors()) {
			String target = vformat("%s:%d", p_path, E.start_line);
			out.add_diagnostic("GDSCRIPT_COMPILE_ERROR", target, E.message);
			Dictionary ed;
			ed["line"] = E.start_line;
			ed["column"] = E.start_column;
			ed["message"] = E.message;
			ed["stage"] = "analyze";
			errors_arr.push_back(ed);
		}
		Dictionary res;
		res["path"] = p_path;
		res["language"] = "gdscript";
		res["valid"] = false;
		res["errors"] = errors_arr;
		out.result = res;
		return out;
	}

	// Compile into an ephemeral GDScript instance to catch compiler-stage errors cleanly.
	Ref<GDScript> test_script;
	test_script.instantiate();
	test_script->set_path_cache(p_path);
	GDScriptCompiler compiler;
	Error compile_err = compiler.compile(&parser, test_script.ptr(), false);
	if (compile_err != OK) {
		out.ok = false;
		int line = compiler.get_error_line();
		String msg = compiler.get_error();
		String target = vformat("%s:%d", p_path, line);
		out.add_diagnostic("GDSCRIPT_COMPILE_ERROR", target, msg);
		Dictionary ed;
		ed["line"] = line;
		ed["column"] = compiler.get_error_column();
		ed["message"] = msg;
		ed["stage"] = "compile";
		errors_arr.push_back(ed);
		Dictionary res;
		res["path"] = p_path;
		res["language"] = "gdscript";
		res["valid"] = false;
		res["errors"] = errors_arr;
		out.result = res;
		return out;
	}

#ifdef DEBUG_ENABLED
	for (const GDScriptWarning &W : parser.get_warnings()) {
		Dictionary wd;
		wd["line"] = W.start_line;
		wd["code"] = GDScriptWarning::get_name_from_code(W.code);
		wd["message"] = W.get_message();
		warnings_arr.push_back(wd);
	}
#endif

	Dictionary res;
	res["path"] = p_path;
	res["language"] = "gdscript";
	res["valid"] = true;
	res["errors"] = errors_arr;
	res["warnings"] = warnings_arr;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::validate_shader(const String &p_path, const String &p_source) const {
	String shader_type = ShaderLanguage::get_shader_type(p_source);
	RSE::ShaderMode mode = RSE::SHADER_SPATIAL;
	if (shader_type == "spatial") {
		mode = RSE::SHADER_SPATIAL;
	} else if (shader_type == "canvas_item") {
		mode = RSE::SHADER_CANVAS_ITEM;
	} else if (shader_type == "particles") {
		mode = RSE::SHADER_PARTICLES;
	} else if (shader_type == "sky") {
		mode = RSE::SHADER_SKY;
	} else if (shader_type == "fog") {
		mode = RSE::SHADER_FOG;
	} else if (shader_type == "texture_blit") {
		mode = RSE::SHADER_TEXTURE_BLIT;
	} else {
		String target = vformat("%s:1", p_path);
		AuthoringOpResult out = AuthoringOpResult::failure("SHADER_COMPILE_ERROR", target, vformat("Missing or invalid shader_type declaration (got '%s').", shader_type));
		Dictionary res;
		res["path"] = p_path;
		res["language"] = "gdshader";
		res["valid"] = false;
		out.result = res;
		return out;
	}

	ShaderTypes *st = ShaderTypes::get_singleton();
	if (!st) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", p_path, "ShaderTypes singleton not initialized.");
	}

	ShaderLanguage sl;
	ShaderLanguage::ShaderCompileInfo info;
	info.functions = st->get_functions(mode);
	info.render_modes = st->get_modes(mode);
	info.stencil_modes = st->get_stencil_modes(mode);
	info.shader_types = st->get_types();

	Error err = sl.compile(p_source, info);
	if (err != OK) {
		int line = sl.get_error_line();
		String msg = sl.get_error_text();
		String target = vformat("%s:%d", p_path, line);
		AuthoringOpResult out = AuthoringOpResult::failure("SHADER_COMPILE_ERROR", target, msg);
		Dictionary res;
		res["path"] = p_path;
		res["language"] = "gdshader";
		res["shader_type"] = shader_type;
		res["valid"] = false;
		res["error_line"] = line;
		res["error_message"] = msg;
		out.result = res;
		return out;
	}

	Dictionary res;
	res["path"] = p_path;
	res["language"] = "gdshader";
	res["shader_type"] = shader_type;
	res["valid"] = true;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SceneService::cmd_script_validate(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", "");
	String content = p_args.get("content", "");
	String lang = p_args.get("language", "");

	if (path.is_empty() && content.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "script.validate", "Provide 'path' or 'content'.");
	}
	if (!path.is_empty() && p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}
	if (content.is_empty()) {
		String abs_path = p_ctx.session ? p_ctx.session->resolve_path(path) : path;
		if (!FileAccess::exists(abs_path)) {
			return AuthoringOpResult::failure("FILE_NOT_FOUND", path, vformat("File '%s' not found.", path));
		}
		content = FileAccess::get_file_as_string(abs_path);
	}

	if (lang.is_empty()) {
		String ext = path.get_extension().to_lower();
		if (ext == "gdshader" || ext == "gdshaderinc") {
			lang = "gdshader";
		} else {
			lang = "gdscript";
		}
	}

	if (path.is_empty()) {
		path = (lang == "gdshader") ? "<inline>.gdshader" : "<inline>.gd";
	}

	if (lang == "gdshader" || lang == "shader") {
		return validate_shader(path, content);
	}
	return validate_gdscript(path, content);
}

AuthoringOpResult SceneService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (p_cmd == "scene.create") {
		return cmd_scene_create(p_args, p_ctx);
	}
	if (p_cmd == "scene.open") {
		return cmd_scene_open(p_args, p_ctx);
	}
	if (p_cmd == "scene.inspect") {
		return cmd_scene_inspect(p_args, p_ctx);
	}
	if (p_cmd == "scene.patch") {
		return cmd_scene_patch(p_args, p_ctx);
	}
	if (p_cmd == "scene.save") {
		return cmd_scene_save(p_args, p_ctx);
	}
	if (p_cmd == "resource.create") {
		return cmd_resource_create(p_args, p_ctx);
	}
	if (p_cmd == "resource.patch") {
		return cmd_resource_patch(p_args, p_ctx);
	}
	if (p_cmd == "resource.inspect") {
		return cmd_resource_inspect(p_args, p_ctx);
	}
	if (p_cmd == "script.create") {
		return cmd_script_create(p_args, p_ctx);
	}
	if (p_cmd == "script.patch") {
		return cmd_script_patch(p_args, p_ctx);
	}
	if (p_cmd == "script.validate") {
		return cmd_script_validate(p_args, p_ctx);
	}
	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("Unknown scene/resource/script command '%s'.", p_cmd));
}

void register_scene_service() {
	AuthoringServiceRegistry::register_service(memnew(SceneService));
}
