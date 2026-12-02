/**************************************************************************/
/*  project_service.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "project_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/config/project_settings.h"
#include "core/input/input_event.h"
#include "core/input/input_map.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/os/keyboard.h"
#include "core/os/os.h"
#include "core/version.h"
#include "editor/export/editor_export.h"
#include "editor/export/editor_export_platform.h"
#include "editor/export/editor_export_preset.h"
#include "editor/export/register_exporters.h"
#include "editor/file_system/editor_file_system.h"
#include "editor/file_system/editor_paths.h"
#include "editor/settings/editor_settings.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"

static bool is_windows_platform_name(const String &p_name) {
	String lower = p_name.to_lower();
	return lower == "windows" || lower == "windows desktop" || lower.contains("windows");
}

String ProjectService::discover_template(const String &p_filename, const AuthoringContext &p_ctx) const {
	Vector<String> candidates;

	// 1. Relative to executable path: bin/godot-agent.exe -> ../templates/<file> and ./templates/<file>
	String exe_dir = OS::get_singleton()->get_executable_path().get_base_dir().replace_char('\\', '/');
	if (!exe_dir.is_empty()) {
		candidates.push_back(exe_dir.path_join("templates").path_join(p_filename).simplify_path());
		candidates.push_back(exe_dir.get_base_dir().path_join("templates").path_join(p_filename).simplify_path());
	}

	// 2. Relative to current working directory and project root.
	{
		Ref<DirAccess> d = DirAccess::open(".");
		if (d.is_valid()) {
			String cur = d->get_current_dir().replace_char('\\', '/');
			candidates.push_back(cur.path_join("templates").path_join(p_filename).simplify_path());
		}
	}
	if (!p_ctx.project_root.is_empty()) {
		candidates.push_back(p_ctx.project_root.path_join("templates").path_join(p_filename).simplify_path());
		candidates.push_back(p_ctx.project_root.get_base_dir().path_join("templates").path_join(p_filename).simplify_path());
	}

	// 3. Standard EditorPaths export_templates/<version>/<file>.
	if (EditorPaths::get_singleton()) {
		String ver = GODOT_VERSION_FULL_CONFIG;
		candidates.push_back(EditorPaths::get_singleton()->get_export_templates_dir().path_join(ver).path_join(p_filename).simplify_path());
	}

	for (int i = 0; i < candidates.size(); i++) {
		if (FileAccess::exists(candidates[i])) {
			return candidates[i];
		}
	}
	return String();
}

bool ProjectService::ensure_export_environment(AuthoringContext &p_ctx, String &r_err) {
	if (!EditorPaths::get_singleton()) {
		EditorPaths::create();
		owned_editor_paths = true;
	}
	if (!EditorSettings::get_singleton()) {
		EditorSettings::create();
		owned_editor_settings = true;
	}

	if (!EditorFileSystem::get_singleton()) {
		// Keep EditorFileSystem off-tree (matching AssetService) so SceneTree::finalize()
		// does not free it prematurely or trigger NOTIFICATION_EXIT_TREE's unchecked memdelete.
		owned_efs = memnew(EditorFileSystem);
		owned_efs->set_use_threads(false);
		owned_efs_id = owned_efs->get_instance_id();
	}

	if (!EditorExport::get_singleton()) {
		// Keep EditorExport off-tree so SceneTree::finalize() (which runs in OS::run() before
		// Main::cleanup()) does not free owned_export while ProjectService still owns it.
		owned_export = memnew(EditorExport);
		owned_export_id = owned_export->get_instance_id();
	}

	if (!exporters_registered) {
		if (EditorExport::get_singleton()->get_export_platform_count() == 0) {
			register_exporters();
		}
		exporters_registered = true;
	}

	return true;
}

void ProjectService::sync_filesystem_for_export() {
	EditorFileSystem *efs = EditorFileSystem::get_singleton();
	if (!efs) {
		return;
	}
	// Run a fresh scan so newly authored scenes/scripts/resources are visible to EditorExportPlatform.
	if (!efs->is_scanning()) {
		efs->scan();
	}
	int guard = 0;
	while (efs->is_scanning() && guard < 10000) {
		OS::get_singleton()->delay_usec(1000);
		efs->notification(Node::NOTIFICATION_PROCESS);
		guard++;
	}
	// One extra process notification to finalize scan actions.
	efs->notification(Node::NOTIFICATION_PROCESS);
}

void ProjectService::save_export_presets_sync(AuthoringContext &p_ctx) {
	EditorExport *ee = EditorExport::get_singleton();
	if (!ee) {
		return;
	}
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation("res://export_presets.cfg");
		p_ctx.session->transaction().record_file_mutation("res://.godot/export_credentials.cfg");
	}

	Ref<ConfigFile> config;
	config.instantiate();
	Ref<ConfigFile> credentials;
	credentials.instantiate();

	for (int i = 0; i < ee->get_export_preset_count(); i++) {
		Ref<EditorExportPreset> preset = ee->get_export_preset(i);
		if (preset.is_null() || preset->get_platform().is_null()) {
			continue;
		}
		if (preset->is_runnable()) {
			config->set_value("runnable_presets", preset->get_platform()->get_name(), preset->get_name());
		}

		String section = "preset." + itos(i);
		config->set_value(section, "name", preset->get_name());
		config->set_value(section, "platform", preset->get_platform()->get_name());
		config->set_value(section, "dedicated_server", preset->is_dedicated_server());
		config->set_value(section, "custom_features", preset->get_custom_features());

		bool save_files = false;
		switch (preset->get_export_filter()) {
			case EditorExportPreset::EXPORT_ALL_RESOURCES:
				config->set_value(section, "export_filter", "all_resources");
				break;
			case EditorExportPreset::EXPORT_SELECTED_SCENES:
				config->set_value(section, "export_filter", "scenes");
				save_files = true;
				break;
			case EditorExportPreset::EXPORT_SELECTED_RESOURCES:
				config->set_value(section, "export_filter", "resources");
				save_files = true;
				break;
			case EditorExportPreset::EXCLUDE_SELECTED_RESOURCES:
				config->set_value(section, "export_filter", "exclude");
				save_files = true;
				break;
			case EditorExportPreset::EXPORT_CUSTOMIZED:
				config->set_value(section, "export_filter", "customized");
				config->set_value(section, "customized_files", preset->get_customized_files());
				break;
		}
		if (save_files) {
			config->set_value(section, "export_files", preset->get_files_to_export());
		}
		config->set_value(section, "include_filter", preset->get_include_filter());
		config->set_value(section, "exclude_filter", preset->get_exclude_filter());
		config->set_value(section, "export_path", preset->get_export_path());
		config->set_value(section, "patches", preset->get_patches());
		config->set_value(section, "encryption_include_filters", preset->get_enc_in_filters_str());
		config->set_value(section, "encryption_exclude_filters", preset->get_enc_ex_filters_str());
		config->set_value(section, "seed", preset->get_seed());
		config->set_value(section, "encrypt_pck", preset->get_enc_pck());
		config->set_value(section, "encrypt_directory", preset->get_enc_directory());
		config->set_value(section, "script_export_mode", preset->get_script_export_mode());
		credentials->set_value(section, "script_encryption_key", preset->get_script_encryption_key());

		String option_section = "preset." + itos(i) + ".options";
		const HashMap<StringName, PropertyInfo> &props = preset->get_properties();
		const HashMap<StringName, Variant> &vals = preset->get_values();
		for (const KeyValue<StringName, Variant> &E : vals) {
			const PropertyInfo *prop = props.getptr(E.key);
			if (prop && (prop->usage & PROPERTY_USAGE_SECRET) && (prop->usage & PROPERTY_USAGE_STORAGE)) {
				credentials->set_value(option_section, String(E.key), E.value);
			} else if (prop && (prop->usage & PROPERTY_USAGE_STORAGE)) {
				config->set_value(option_section, String(E.key), E.value);
			} else {
				config->set_value(option_section, String(E.key), E.value);
			}
		}
	}

	String cfg_path = p_ctx.session ? p_ctx.session->resolve_path("res://export_presets.cfg") : String("res://export_presets.cfg");
	String cred_dir = p_ctx.session ? p_ctx.session->resolve_path("res://.godot") : ProjectSettings::get_singleton()->globalize_path("res://.godot");
	if (!DirAccess::dir_exists_absolute(cred_dir)) {
		DirAccess::make_dir_recursive_absolute(cred_dir);
	}
	String cred_path = cred_dir.path_join("export_credentials.cfg");
	config->save(cfg_path);
	credentials->save(cred_path);
}

void ProjectService::shutdown() {
	if (owned_export) {
		if (ObjectDB::get_instance(owned_export_id) == owned_export) {
			for (int i = 0; i < owned_export->get_export_platform_count(); i++) {
				Ref<EditorExportPlatform> plat = owned_export->get_export_platform(i);
				if (plat.is_valid()) {
					plat->cleanup();
				}
			}
			if (owned_export->get_parent()) {
				owned_export->get_parent()->remove_child(owned_export);
			}
			memdelete(owned_export);
		}
		owned_export = nullptr;
		owned_export_id = ObjectID();
	}
	if (owned_efs) {
		if (ObjectDB::get_instance(owned_efs_id) == owned_efs && EditorFileSystem::get_singleton() == owned_efs) {
			if (owned_efs->get_parent()) {
				owned_efs->get_parent()->remove_child(owned_efs);
			}
			memdelete(owned_efs);
		}
		owned_efs = nullptr;
		owned_efs_id = ObjectID();
	}
	if (owned_editor_settings && EditorSettings::get_singleton()) {
		EditorSettings::destroy();
		owned_editor_settings = false;
	}
	if (owned_editor_paths && EditorPaths::get_singleton()) {
		EditorPaths::free();
		owned_editor_paths = false;
	}
}

Vector<AuthoringCommandSpec> ProjectService::get_command_specs() const {
	Vector<AuthoringCommandSpec> specs;

	{
		AuthoringCommandSpec s;
		s.cmd = "project.init";
		s.summary = "Initialize a Godot project.godot file in the target or active project directory.";
		Dictionary props;
		props["path"] = AuthoringSchema::string_prop("Directory path to initialize (defaults to active project root)");
		props["name"] = AuthoringSchema::string_prop("Project display name (application/config/name)");
		props["main_scene"] = AuthoringSchema::string_prop("Optional main scene path (res://...)");
		props["rendering_method"] = AuthoringSchema::string_prop("Optional rendering method ('forward_plus', 'mobile', 'gl_compatibility')");
		props["viewport_width"] = AuthoringSchema::integer_prop("Optional window/size/viewport_width");
		props["viewport_height"] = AuthoringSchema::integer_prop("Optional window/size/viewport_height");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.get_settings";
		s.summary = "Read one or more ProjectSettings keys (or all keys matching a prefix).";
		Dictionary props;
		props["key"] = AuthoringSchema::string_prop("Single ProjectSettings key");
		props["keys"] = AuthoringSchema::array_prop(AuthoringSchema::string_prop(), "List of ProjectSettings keys");
		props["prefix"] = AuthoringSchema::string_prop("Optional key prefix filter (e.g. 'application/', 'input/')");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.set_settings";
		s.summary = "Update one or more ProjectSettings keys and persist to project.godot.";
		Dictionary props;
		props["settings"] = AuthoringSchema::object(Dictionary(), Array(), true);
		props["key"] = AuthoringSchema::string_prop("Single setting key (alternative to settings map)");
		props["value"] = AuthoringSchema::any_prop("Value for single setting key");
		s.args_schema = AuthoringSchema::object(props);
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.set_input_map";
		s.summary = "Define or replace an InputMap action and its input events in ProjectSettings and project.godot.";
		Dictionary props;
		props["action"] = AuthoringSchema::string_prop("Input action name (e.g. 'move_left', 'jump')");
		props["deadzone"] = AuthoringSchema::number_prop("Deadzone threshold (default 0.5)");
		props["events"] = AuthoringSchema::array_prop(AuthoringSchema::object(), "Array of event specs ({type:'key', keycode:'W'|int}, {type:'mouse_button', button_index:1}, {type:'joypad_button', button_index:0}, {type:'joypad_motion', axis:0, axis_value:1.0})");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("action", "events"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.add_autoload";
		s.summary = "Register a script or scene autoload singleton in project.godot.";
		Dictionary props;
		props["name"] = AuthoringSchema::string_prop("Autoload singleton name");
		props["path"] = AuthoringSchema::string_prop("res:// path to script or scene");
		props["singleton"] = AuthoringSchema::boolean_prop("Enable singleton prefix '*' (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("name", "path"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.export_preset_upsert";
		s.summary = "Create or update an export preset in export_presets.cfg with automatic local template discovery.";
		Dictionary props;
		props["name"] = AuthoringSchema::string_prop("Preset name (e.g. 'Windows Desktop')");
		props["platform"] = AuthoringSchema::string_prop("Platform name (default 'Windows Desktop')");
		props["export_path"] = AuthoringSchema::string_prop("Default output executable/pack path");
		props["runnable"] = AuthoringSchema::boolean_prop("Mark preset as runnable (default true)");
		props["embed_pck"] = AuthoringSchema::boolean_prop("Embed PCK in executable (binary_format/embed_pck, default true)");
		props["options"] = AuthoringSchema::object(Dictionary(), Array(), true);
		props["include_filter"] = AuthoringSchema::string_prop("Comma-separated include filters");
		props["exclude_filter"] = AuthoringSchema::string_prop("Comma-separated exclude filters");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("name"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.export";
		s.summary = "Export a standalone runnable binary using headless EditorExport and return {kind:'export_bin', path}.";
		Dictionary props;
		props["preset"] = AuthoringSchema::string_prop("Export preset name");
		props["output_path"] = AuthoringSchema::string_prop("Output executable path (defaults to preset export_path)");
		props["path"] = AuthoringSchema::string_prop("Alias for output_path");
		props["debug"] = AuthoringSchema::boolean_prop("Export debug build (default true; false for release)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("preset"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.export_pack";
		s.summary = "Export a standalone .pck resource pack using headless EditorExport.";
		Dictionary props;
		props["preset"] = AuthoringSchema::string_prop("Export preset name");
		props["output_path"] = AuthoringSchema::string_prop("Output .pck file path");
		props["path"] = AuthoringSchema::string_prop("Alias for output_path");
		props["debug"] = AuthoringSchema::boolean_prop("Debug pack (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("preset"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "project.export_zip";
		s.summary = "Export a standalone .zip resource pack using headless EditorExport.";
		Dictionary props;
		props["preset"] = AuthoringSchema::string_prop("Export preset name");
		props["output_path"] = AuthoringSchema::string_prop("Output .zip file path");
		props["path"] = AuthoringSchema::string_prop("Alias for output_path");
		props["debug"] = AuthoringSchema::boolean_prop("Debug zip (default true)");
		s.args_schema = AuthoringSchema::object(props, AuthoringSchema::req("preset"));
		s.result_schema = AuthoringSchema::object();
		s.mutates_project = true;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult ProjectService::cmd_init(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String dir_path = p_args.get("path", "");
	if (dir_path.is_empty()) {
		dir_path = p_ctx.project_root;
	}
	if (dir_path.is_empty() && ProjectSettings::get_singleton()) {
		dir_path = ProjectSettings::get_singleton()->get_resource_path();
	}
	if (dir_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "project.init.path", "No target directory specified and no active project root.");
	}
	dir_path = dir_path.replace_char('\\', '/').simplify_path();

	if (p_ctx.session) {
		p_ctx.session->transaction().record_dir_creation(dir_path);
	}
	if (!DirAccess::dir_exists_absolute(dir_path)) {
		Error mk_err = DirAccess::make_dir_recursive_absolute(dir_path);
		if (mk_err != OK) {
			return AuthoringOpResult::failure("IO_ERROR", dir_path, vformat("Failed to create project directory '%s' (err %d).", dir_path, int(mk_err)));
		}
	}

	String dot_godot = dir_path.path_join(".godot");
	if (!DirAccess::dir_exists_absolute(dot_godot)) {
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(dot_godot);
		}
		DirAccess::make_dir_recursive_absolute(dot_godot);
	}

	String proj_file = dir_path.path_join("project.godot");
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(proj_file);
	}

	Ref<ConfigFile> cfg;
	cfg.instantiate();
	if (FileAccess::exists(proj_file)) {
		cfg->load(proj_file);
	}

	cfg->set_value("", "config_version", 5);
	String proj_name = p_args.get("name", dir_path.get_file());
	if (proj_name.is_empty()) {
		proj_name = "GodotAgentProject";
	}
	cfg->set_value("application", "config/name", proj_name);

	PackedStringArray features;
	features.push_back(String(GODOT_VERSION_BRANCH));
	String rendering_method = p_args.get("rendering_method", "forward_plus");
	if (rendering_method == "forward_plus") {
		features.push_back("Forward Plus");
	} else if (rendering_method == "mobile") {
		features.push_back("Mobile");
	} else if (rendering_method == "gl_compatibility") {
		features.push_back("GL Compatibility");
	}
	cfg->set_value("application", "config/features", features);

	if (p_args.has("main_scene")) {
		cfg->set_value("application", "run/main_scene", String(p_args["main_scene"]));
	}
	if (p_args.has("viewport_width")) {
		cfg->set_value("display", "window/size/viewport_width", int(p_args["viewport_width"]));
	}
	if (p_args.has("viewport_height")) {
		cfg->set_value("display", "window/size/viewport_height", int(p_args["viewport_height"]));
	}
	if (p_args.has("rendering_method")) {
		cfg->set_value("rendering", "renderer/rendering_method", rendering_method);
	}

	Error save_err = cfg->save(proj_file);
	if (save_err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", proj_file, vformat("Failed to write '%s' (err %d).", proj_file, int(save_err)));
	}

	// Load/update ProjectSettings if pointing to this project.
	if (ProjectSettings::get_singleton()) {
		ProjectSettings::get_singleton()->setup(dir_path, String(), false);
		ProjectSettings::get_singleton()->set_setting("application/config/name", proj_name);
		if (p_args.has("main_scene")) {
			ProjectSettings::get_singleton()->set_setting("application/run/main_scene", String(p_args["main_scene"]));
		}
	}
	p_ctx.project_root = dir_path;
	if (p_ctx.session) {
		p_ctx.session->set_project_root(dir_path);
	}

	Dictionary res;
	res["project_root"] = dir_path;
	res["project_file"] = proj_file;
	res["name"] = proj_name;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_get_settings(const Dictionary &p_args, AuthoringContext &p_ctx) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", "ProjectSettings", "ProjectSettings singleton is not available.");
	}

	Dictionary values;
	if (p_args.has("key")) {
		String key = p_args["key"];
		if (ps->has_setting(key)) {
			values[key] = ProtocolSchema::to_json_compatible(ps->get_setting(key));
		} else {
			values[key] = Variant();
		}
	} else if (p_args.has("keys")) {
		Array keys = p_args["keys"];
		for (int i = 0; i < keys.size(); i++) {
			String key = keys[i];
			values[key] = ps->has_setting(key) ? ProtocolSchema::to_json_compatible(ps->get_setting(key)) : Variant();
		}
	} else {
		String prefix = p_args.get("prefix", "");
		List<PropertyInfo> props;
		ps->get_property_list(&props);
		for (const PropertyInfo &pi : props) {
			if (!(pi.usage & PROPERTY_USAGE_STORAGE)) {
				continue;
			}
			if (!prefix.is_empty() && !pi.name.begins_with(prefix)) {
				continue;
			}
			values[pi.name] = ProtocolSchema::to_json_compatible(ps->get_setting(pi.name));
		}
	}

	Dictionary res;
	res["settings"] = values;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_set_settings(const Dictionary &p_args, AuthoringContext &p_ctx) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", "ProjectSettings", "ProjectSettings singleton is not available.");
	}

	Dictionary to_set;
	if (p_args.has("settings") && p_args["settings"].get_type() == Variant::DICTIONARY) {
		to_set = p_args["settings"];
	} else if (p_args.has("key")) {
		to_set[String(p_args["key"])] = p_args.get("value", Variant());
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "project.set_settings", "Provide 'settings' object or 'key'+'value'.");
	}

	Array updated;
	Array keys = to_set.keys();
	for (int i = 0; i < keys.size(); i++) {
		String key = keys[i];
		Variant val = to_set[key];
		// Convert to existing setting's Variant::Type if known.
		if (ps->has_setting(key)) {
			Variant cur = ps->get_setting(key);
			if (cur.get_type() != Variant::NIL && val.get_type() != Variant::NIL) {
				Variant converted;
				String err_msg;
				if (ProtocolSchema::from_json_compatible(val, cur.get_type(), converted, PROPERTY_HINT_NONE, String(), &err_msg)) {
					val = converted;
				}
			}
		}
		if (p_ctx.session) {
			p_ctx.session->transaction().record_project_setting_key(key);
		}
		ps->set_setting(key, val);
		updated.push_back(key);
	}

	Error err = ps->save();
	if (err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", "res://project.godot", vformat("Failed to save project.godot (err %d).", int(err)));
	}

	Dictionary res;
	res["updated"] = updated;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_set_input_map(const Dictionary &p_args, AuthoringContext &p_ctx) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", "ProjectSettings", "ProjectSettings singleton is not available.");
	}

	String action = p_args.get("action", "");
	if (action.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "project.set_input_map.action", "'action' must be non-empty.");
	}
	double deadzone = p_args.has("deadzone") ? double(p_args["deadzone"]) : 0.5;
	Array raw_events = p_args.get("events", Array());

	Array events_arr;
	Vector<Ref<InputEvent>> built_events;
	for (int i = 0; i < raw_events.size(); i++) {
		if (raw_events[i].get_type() != Variant::DICTIONARY) {
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("events[%d]", i), "Each input event must be an object.");
		}
		Dictionary ev_d = raw_events[i];
		String etype = ev_d.get("type", "key");
		if (etype == "key") {
			Ref<InputEventKey> ev;
			ev.instantiate();
			Variant kc = ev_d.get("keycode", ev_d.get("physical_keycode", Variant()));
			Key key = Key::NONE;
			if (kc.get_type() == Variant::STRING) {
				key = find_keycode(String(kc));
				if (key == Key::NONE) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("events[%d].keycode", i), vformat("Unknown keycode name '%s'.", String(kc)));
				}
			} else if (kc.get_type() == Variant::INT || kc.get_type() == Variant::FLOAT) {
				key = static_cast<Key>(int64_t(kc));
			} else {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("events[%d].keycode", i), "Key event requires 'keycode' string or integer.");
			}
			if (ev_d.has("physical_keycode") || bool(ev_d.get("physical", true))) {
				ev->set_physical_keycode(key);
			} else {
				ev->set_keycode(key);
			}
			ev->set_shift_pressed(bool(ev_d.get("shift", false)));
			ev->set_ctrl_pressed(bool(ev_d.get("ctrl", false)));
			ev->set_alt_pressed(bool(ev_d.get("alt", false)));
			ev->set_meta_pressed(bool(ev_d.get("meta", false)));
			events_arr.push_back(ev);
			built_events.push_back(ev);
		} else if (etype == "mouse_button") {
			Ref<InputEventMouseButton> ev;
			ev.instantiate();
			int btn = int(ev_d.get("button_index", int(MouseButton::LEFT)));
			ev->set_button_index(static_cast<MouseButton>(btn));
			events_arr.push_back(ev);
			built_events.push_back(ev);
		} else if (etype == "joypad_button") {
			Ref<InputEventJoypadButton> ev;
			ev.instantiate();
			int btn = int(ev_d.get("button_index", 0));
			ev->set_button_index(static_cast<JoyButton>(btn));
			events_arr.push_back(ev);
			built_events.push_back(ev);
		} else if (etype == "joypad_motion") {
			Ref<InputEventJoypadMotion> ev;
			ev.instantiate();
			int axis = int(ev_d.get("axis", 0));
			float axis_val = float(ev_d.get("axis_value", 1.0));
			ev->set_axis(static_cast<JoyAxis>(axis));
			ev->set_axis_value(axis_val);
			events_arr.push_back(ev);
			built_events.push_back(ev);
		} else {
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("events[%d].type", i), vformat("Unsupported input event type '%s'.", etype));
		}
	}

	Dictionary action_cfg;
	action_cfg["deadzone"] = deadzone;
	action_cfg["events"] = events_arr;

	String setting_key = "input/" + action;
	if (p_ctx.session) {
		p_ctx.session->transaction().record_project_setting_key(setting_key);
	}
	ps->set_setting(setting_key, action_cfg);
	Error err = ps->save();
	if (err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", "res://project.godot", vformat("Failed to save project.godot (err %d).", int(err)));
	}

	// Update live InputMap singleton immediately so sim.* can use the action in the same daemon session.
	InputMap *im = InputMap::get_singleton();
	if (im) {
		StringName aname(action);
		if (im->has_action(aname)) {
			im->action_erase_events(aname);
			im->action_set_deadzone(aname, deadzone);
		} else {
			im->add_action(aname, deadzone);
		}
		for (int i = 0; i < built_events.size(); i++) {
			im->action_add_event(aname, built_events[i]);
		}
	}

	Dictionary res;
	res["action"] = action;
	res["deadzone"] = deadzone;
	res["event_count"] = built_events.size();
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_add_autoload(const Dictionary &p_args, AuthoringContext &p_ctx) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	if (!ps) {
		return AuthoringOpResult::failure("INTERNAL_ERROR", "ProjectSettings", "ProjectSettings singleton is not available.");
	}

	String name = p_args.get("name", "");
	String path = p_args.get("path", "");
	bool singleton = p_args.has("singleton") ? bool(p_args["singleton"]) : true;

	if (name.is_empty() || path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "project.add_autoload", "Both 'name' and 'path' are required.");
	}
	if (p_ctx.session) {
		path = p_ctx.session->to_res_path(path);
	}

	String value = singleton ? ("*" + path) : path;
	String key = "autoload/" + name;
	if (p_ctx.session) {
		p_ctx.session->transaction().record_project_setting_key(key);
	}
	ps->set_setting(key, value);
	Error err = ps->save();
	if (err != OK) {
		return AuthoringOpResult::failure("IO_ERROR", "res://project.godot", vformat("Failed to save project.godot (err %d).", int(err)));
	}

	Dictionary res;
	res["name"] = name;
	res["path"] = path;
	res["singleton"] = singleton;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_export_preset_upsert(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String init_err;
	if (!ensure_export_environment(p_ctx, init_err)) {
		return AuthoringOpResult::failure("EXPORT_FAILED", "project.export_preset_upsert", init_err);
	}

	EditorExport *ee = EditorExport::get_singleton();
	if (FileAccess::exists("res://export_presets.cfg") && ee->get_export_preset_count() == 0) {
		ee->load_config();
	}

	String preset_name = p_args.get("name", "");
	String platform_name = p_args.get("platform", "Windows Desktop");
	if (preset_name.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "project.export_preset_upsert.name", "'name' is required.");
	}

	// Find matching platform (case-insensitive / shorthand support).
	Ref<EditorExportPlatform> platform;
	for (int i = 0; i < ee->get_export_platform_count(); i++) {
		Ref<EditorExportPlatform> p = ee->get_export_platform(i);
		if (p.is_valid()) {
			String pname = p->get_name();
			if (pname.nocasecmp_to(platform_name) == 0 || (is_windows_platform_name(platform_name) && is_windows_platform_name(pname))) {
				platform = p;
				break;
			}
		}
	}
	if (platform.is_null()) {
		Array avail;
		for (int i = 0; i < ee->get_export_platform_count(); i++) {
			avail.push_back(ee->get_export_platform(i)->get_name());
		}
		Dictionary schema;
		schema["available_platforms"] = avail;
		return AuthoringOpResult::failure("EXPORT_FAILED", platform_name, vformat("Export platform '%s' not found.", platform_name), schema);
	}

	// Find existing preset by name or create a new one.
	Ref<EditorExportPreset> preset;
	bool created = false;
	for (int i = 0; i < ee->get_export_preset_count(); i++) {
		Ref<EditorExportPreset> p = ee->get_export_preset(i);
		if (p.is_valid() && p->get_name() == preset_name) {
			preset = p;
			break;
		}
	}
	if (preset.is_null()) {
		preset = platform->create_preset();
		preset->set_name(preset_name);
		ee->add_export_preset(preset);
		created = true;
	}

	bool runnable = p_args.has("runnable") ? bool(p_args["runnable"]) : true;
	if (runnable && ee->is_inside_tree()) {
		ee->set_runnable_preset(preset);
	}
	if (p_args.has("export_path")) {
		preset->set_export_path(String(p_args["export_path"]));
	}
	if (p_args.has("include_filter")) {
		preset->set_include_filter(String(p_args["include_filter"]));
	}
	if (p_args.has("exclude_filter")) {
		preset->set_exclude_filter(String(p_args["exclude_filter"]));
	}
	bool embed_pck = p_args.has("embed_pck") ? bool(p_args["embed_pck"]) : true;
	preset->set(SNAME("binary_format/embed_pck"), embed_pck);

	// Auto-discover local Windows export templates if not overridden.
	String discovered_debug;
	String discovered_release;
	if (is_windows_platform_name(platform->get_name())) {
		String cur_debug = preset->get(SNAME("custom_template/debug"));
		String cur_release = preset->get(SNAME("custom_template/release"));
		if (cur_debug.is_empty()) {
			discovered_debug = discover_template("windows_debug_x86_64.exe", p_ctx);
			if (!discovered_debug.is_empty()) {
				preset->set(SNAME("custom_template/debug"), discovered_debug);
			}
		} else {
			discovered_debug = cur_debug;
		}
		if (cur_release.is_empty()) {
			discovered_release = discover_template("windows_release_x86_64.exe", p_ctx);
			if (!discovered_release.is_empty()) {
				preset->set(SNAME("custom_template/release"), discovered_release);
			}
		} else {
			discovered_release = cur_release;
		}
	}

	if (p_args.has("options") && p_args["options"].get_type() == Variant::DICTIONARY) {
		Dictionary opts = p_args["options"];
		Array okeys = opts.keys();
		for (int i = 0; i < okeys.size(); i++) {
			String k = okeys[i];
			preset->set(StringName(k), opts[k]);
		}
	}

	save_export_presets_sync(p_ctx);

	Dictionary res;
	res["name"] = preset->get_name();
	res["platform"] = platform->get_name();
	res["created"] = created;
	res["export_path"] = preset->get_export_path();
	res["debug_template"] = discovered_debug;
	res["release_template"] = discovered_release;
	res["presets_file"] = "res://export_presets.cfg";
	return AuthoringOpResult::success(res);
}

AuthoringOpResult ProjectService::cmd_export_common(const String &p_mode, const Dictionary &p_args, AuthoringContext &p_ctx) {
	String init_err;
	if (!ensure_export_environment(p_ctx, init_err)) {
		return AuthoringOpResult::failure("EXPORT_FAILED", p_mode, init_err);
	}

	EditorExport *ee = EditorExport::get_singleton();
	if (FileAccess::exists("res://export_presets.cfg")) {
		// Ensure latest export_presets.cfg is loaded.
		if (ee->get_export_preset_count() == 0) {
			ee->load_config();
		}
	}

	String preset_name = p_args.get("preset", "");
	bool debug = p_args.has("debug") ? bool(p_args["debug"]) : true;

	Ref<EditorExportPreset> preset;
	for (int i = 0; i < ee->get_export_preset_count(); i++) {
		Ref<EditorExportPreset> p = ee->get_export_preset(i);
		if (p.is_valid() && p->get_name() == preset_name) {
			preset = p;
			break;
		}
	}
	if (preset.is_null()) {
		return AuthoringOpResult::failure("EXPORT_FAILED", preset_name, vformat("Export preset '%s' not found. Call project.export_preset_upsert first.", preset_name));
	}

	Ref<EditorExportPlatform> platform = preset->get_platform();
	if (platform.is_null()) {
		return AuthoringOpResult::failure("EXPORT_FAILED", preset_name, "Export preset has no valid platform.");
	}

	String out_path = p_args.has("output_path") ? String(p_args["output_path"]) : String(p_args.get("path", ""));
	if (out_path.is_empty()) {
		out_path = preset->get_export_path();
	}
	if (out_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "output_path", "Specify 'output_path' or set 'export_path' on the preset.");
	}
	if (p_ctx.session) {
		out_path = p_ctx.session->resolve_path(out_path);
	}

	// Auto-populate Windows custom template paths if missing on preset.
	if (is_windows_platform_name(platform->get_name())) {
		if (debug && String(preset->get(SNAME("custom_template/debug"))).is_empty()) {
			String tmpl = discover_template("windows_debug_x86_64.exe", p_ctx);
			if (!tmpl.is_empty()) {
				preset->set(SNAME("custom_template/debug"), tmpl);
			}
		} else if (!debug && String(preset->get(SNAME("custom_template/release"))).is_empty()) {
			String tmpl = discover_template("windows_release_x86_64.exe", p_ctx);
			if (!tmpl.is_empty()) {
				preset->set(SNAME("custom_template/release"), tmpl);
			}
		}
	}

	String parent_dir = out_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
		DirAccess::make_dir_recursive_absolute(parent_dir);
	}
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(out_path);
	}

	// Synchronize EditorFileSystem before exporting so every resource in res:// is discovered.
	sync_filesystem_for_export();

	platform->clear_messages();
	Error err = OK;
	if (p_mode == "project.export") {
		String cfg_err;
		bool missing_templates = false;
		if (!platform->can_export(preset, cfg_err, missing_templates, debug)) {
			return AuthoringOpResult::failure("EXPORT_FAILED", preset_name, vformat("Cannot export '%s': %s", preset_name, cfg_err.strip_edges()));
		}
		err = platform->export_project(preset, debug, out_path, 0);
	} else if (p_mode == "project.export_pack") {
		err = platform->export_pack(preset, debug, out_path, 0);
	} else if (p_mode == "project.export_zip") {
		err = platform->export_zip(preset, debug, out_path, 0);
	}

	Array messages;
	for (int i = 0; i < platform->get_message_count(); i++) {
		EditorExportPlatform::ExportMessage msg = platform->get_message(i);
		Dictionary md;
		md["category"] = msg.category;
		md["text"] = msg.text;
		md["type"] = int(msg.msg_type);
		messages.push_back(md);
	}

	if (err != OK) {
		String detail = vformat("Export failed with error code %d.", int(err));
		if (platform->get_message_count() > 0) {
			detail += " " + platform->get_message(platform->get_message_count() - 1).text;
		}
		return AuthoringOpResult::failure("EXPORT_FAILED", out_path, detail);
	}

	// Copy D3D12Core.dll alongside Windows binary if present in templates/ and not yet copied.
	if (p_mode == "project.export" && is_windows_platform_name(platform->get_name())) {
		String d3d12_src = discover_template("D3D12Core.dll", p_ctx);
		if (!d3d12_src.is_empty()) {
			String d3d12_dst = out_path.get_base_dir().path_join("D3D12Core.dll");
			if (!FileAccess::exists(d3d12_dst)) {
				DirAccess::copy_absolute(d3d12_src, d3d12_dst);
			}
		}
	}

	int64_t size_bytes = 0;
	if (FileAccess::exists(out_path)) {
		Ref<FileAccess> f = FileAccess::open(out_path, FileAccess::READ);
		if (f.is_valid()) {
			size_bytes = f->get_length();
		}
	}

	Dictionary res;
	res["preset"] = preset_name;
	res["platform"] = platform->get_name();
	res["debug"] = debug;
	res["path"] = out_path;
	res["size_bytes"] = size_bytes;
	res["messages"] = messages;

	AuthoringOpResult out = AuthoringOpResult::success(res);
	out.add_artifact("export_bin", out_path);
	return out;
}

AuthoringOpResult ProjectService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (p_cmd == "project.init") {
		return cmd_init(p_args, p_ctx);
	}
	if (p_cmd == "project.get_settings") {
		return cmd_get_settings(p_args, p_ctx);
	}
	if (p_cmd == "project.set_settings") {
		return cmd_set_settings(p_args, p_ctx);
	}
	if (p_cmd == "project.set_input_map") {
		return cmd_set_input_map(p_args, p_ctx);
	}
	if (p_cmd == "project.add_autoload") {
		return cmd_add_autoload(p_args, p_ctx);
	}
	if (p_cmd == "project.export_preset_upsert") {
		return cmd_export_preset_upsert(p_args, p_ctx);
	}
	if (p_cmd == "project.export" || p_cmd == "project.export_pack" || p_cmd == "project.export_zip") {
		return cmd_export_common(p_cmd, p_args, p_ctx);
	}
	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("Unknown project command '%s'.", p_cmd));
}

void register_project_service() {
	AuthoringServiceRegistry::register_service(memnew(ProjectService));
}
