/**************************************************************************/
/*  register_authoring_types.cpp                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "register_authoring_types.h"

#include "authoring/core/authoring_host.h"
#include "authoring/core/authoring_service.h"
#include "authoring/core/doc_registry.h"
#include "authoring/core/script_class_registry.h"
#include "authoring/services/animation_service.h"
#include "authoring/services/asset_service.h"
#include "authoring/services/bake_service.h"
#include "authoring/services/debugger_service.h"
#include "authoring/services/filesystem_service.h"
#include "authoring/services/geometry_service.h"
#include "authoring/services/gridmap_service.h"
#include "authoring/services/navpoly_service.h"
#include "authoring/services/rig_service.h"
#include "authoring/services/sim_capture_service.h"
#include "authoring/services/tilemap_service.h"

#include "core/config/project_settings.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/object/class_db.h"
#include "core/object/script_language.h"
#include "core/os/os.h"

#include "editor/debugger/editor_debugger_server.h"
#include "editor/editor_string_names.h"
#include "editor/export/editor_export_platform.h"
#include "editor/export/editor_export_platform_apple_embedded.h"
#include "editor/export/editor_export_platform_extension.h"
#include "editor/export/editor_export_platform_pc.h"
#include "editor/export/editor_export_plugin.h"
#include "editor/export/register_exporters.h"
#include "editor/file_system/editor_file_system.h"
#include "editor/file_system/editor_paths.h"
#include "editor/import/3d/resource_importer_obj.h"
#include "editor/import/3d/resource_importer_scene.h"
#include "editor/import/editor_import_plugin.h"
#include "editor/import/resource_importer_bitmask.h"
#include "editor/import/resource_importer_bmfont.h"
#include "editor/import/resource_importer_csv_translation.h"
#include "editor/import/resource_importer_dynamic_font.h"
#include "editor/import/resource_importer_image.h"
#include "editor/import/resource_importer_imagefont.h"
#include "editor/import/resource_importer_layered_texture.h"
#include "editor/import/resource_importer_shader_file.h"
#include "editor/import/resource_importer_streamed_texture.h"
#include "editor/import/resource_importer_svg.h"
#include "editor/import/resource_importer_texture.h"
#include "editor/import/resource_importer_texture_atlas.h"
#include "editor/import/resource_importer_wav.h"
#include "editor/plugins/editor_resource_conversion_plugin.h"
#include "editor/settings/editor_settings.h"
#include "editor/translations/editor_translation_parser.h"

void register_authoring_types() {
	OS::get_singleton()->benchmark_begin_measure("Authoring", "Register Types");

	ResourceLoader::set_timestamp_on_load(true);
	ResourceSaver::set_timestamp_on_save(true);

	EditorStringNames::create();
	ScriptClassRegistry::create();

	GDREGISTER_CLASS(EditorPaths);
	GDREGISTER_CLASS(EditorTranslationParserPlugin);
	GDREGISTER_CLASS(EditorImportPlugin);
	GDREGISTER_VIRTUAL_CLASS(EditorSettings);
	GDREGISTER_ABSTRACT_CLASS(EditorFileSystem);
	GDREGISTER_CLASS(EditorFileSystemDirectory);
	GDREGISTER_VIRTUAL_CLASS(EditorFileSystemImportFormatSupportQuery);

	GDREGISTER_CLASS(EditorExportPlugin);
	GDREGISTER_ABSTRACT_CLASS(EditorExportPlatform);
	GDREGISTER_ABSTRACT_CLASS(EditorExportPlatformPC);
	GDREGISTER_ABSTRACT_CLASS(EditorExportPlatformAppleEmbedded);
	GDREGISTER_CLASS(EditorExportPlatformExtension);
	GDREGISTER_ABSTRACT_CLASS(EditorExportPreset);

	register_exporter_types();

	GDREGISTER_CLASS(EditorResourceConversionPlugin);

	// 3D scene import pipeline classes.
	GDREGISTER_CLASS(EditorSceneFormatImporter);
	GDREGISTER_CLASS(EditorScenePostImportPlugin);
	GDREGISTER_CLASS(EditorScenePostImport);

	// Built-in resource importers.
	GDREGISTER_CLASS(ResourceImporterBitMap);
	GDREGISTER_CLASS(ResourceImporterBMFont);
	GDREGISTER_CLASS(ResourceImporterCSVTranslation);
	GDREGISTER_CLASS(ResourceImporterDynamicFont);
	GDREGISTER_CLASS(ResourceImporterImage);
	GDREGISTER_CLASS(ResourceImporterImageFont);
	GDREGISTER_CLASS(ResourceImporterSVG);
	GDREGISTER_CLASS(ResourceImporterLayeredTexture);
	GDREGISTER_CLASS(ResourceImporterOBJ);
	GDREGISTER_CLASS(ResourceImporterScene);
	GDREGISTER_CLASS(ResourceImporterShaderFile);
	GDREGISTER_CLASS(ResourceImporterTexture);
	GDREGISTER_CLASS(ResourceImporterTextureAtlas);
	GDREGISTER_CLASS(ResourceImporterWAV);
	GDREGISTER_CLASS(ResourceImporterStreamedTexture);

	// Authoring project settings defaults (matching upstream editor settings keys).
	GLOBAL_DEF(PropertyInfo(Variant::STRING, "editor/run/main_run_args", PROPERTY_HINT_NONE, "monospace"), "");
	GLOBAL_DEF(PropertyInfo(Variant::STRING, "editor/script/templates_search_path", PROPERTY_HINT_DIR), "res://script_templates");
	GLOBAL_DEF("editor/naming/default_signal_callback_name", "_on_{node_name}_{signal_name}");
	GLOBAL_DEF("editor/naming/default_signal_callback_to_self_name", "_on_{signal_name}");
	GLOBAL_DEF(PropertyInfo(Variant::INT, "editor/naming/scene_name_casing", PROPERTY_HINT_ENUM, "Auto,PascalCase,snake_case,kebab-case,camelCase"), AuthoringHost::SCENE_NAME_CASING_SNAKE_CASE);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "editor/naming/script_name_casing", PROPERTY_HINT_ENUM, "Auto,PascalCase,snake_case,kebab-case,camelCase"), ScriptLanguage::SCRIPT_NAME_CASING_AUTO);
	GLOBAL_DEF("editor/import/reimport_missing_imported_files", true);
	GLOBAL_DEF("editor/import/use_multiple_threads", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "editor/import/atlas_max_width", PROPERTY_HINT_RANGE, "128,8192,1,or_greater"), 2048);
	GLOBAL_DEF("editor/export/convert_text_resources_to_binary", true);
	GLOBAL_DEF("editor/version_control/plugin_name", "");
	GLOBAL_DEF("editor/version_control/autoload_on_startup", false);

	// Enable GDScript local-variable stack tracking in authoring mode before ScriptServer::init_languages() runs
	// so DebuggerService captures complete local variables on runtime script errors.
	if (ProjectSettings::get_singleton() && !ProjectSettings::get_singleton()->has_setting("debug/settings/gdscript/always_track_local_variables")) {
		ProjectSettings::get_singleton()->set_setting("debug/settings/gdscript/always_track_local_variables", true);
	}

	// Register GDExtension documentation callbacks headlessly.
	DocRegistry::init_gdext_pointers();

	// Register all native AuthoringService implementations.
	AuthoringService::register_all(); // system, project, scene/resource/script
	register_asset_service();
	register_filesystem_service();
	register_geometry_service();
	register_rig_service();
	register_bake_service();
	register_tilemap_service();
	register_gridmap_service();
	register_navpoly_service();
	register_animation_service();
	register_sim_capture_service();
	register_debugger_service();

	OS::get_singleton()->benchmark_end_measure("Authoring", "Register Types");
}

void unregister_authoring_types() {
	OS::get_singleton()->benchmark_begin_measure("Authoring", "Unregister Types");

	// Cleanly shut down and free all AuthoringService instances before ObjectDB::cleanup().
	AuthoringServiceRegistry::clear();

	ResourceImporterScene::clean_up_importer_plugins();
	EditorDebuggerServer::deinitialize();
	if (EditorTranslationParser::get_singleton()) {
		EditorTranslationParser::get_singleton()->clean_parsers();
	}

	DocRegistry::cleanup_doc();
	AuthoringHost::cleanup();
	ScriptClassRegistry::free();

	if (EditorPaths::get_singleton()) {
		EditorPaths::free();
	}
	EditorStringNames::free();

	OS::get_singleton()->benchmark_end_measure("Authoring", "Unregister Types");
}
