/**************************************************************************/
/*  android_export_helpers.cpp                                            */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "android_export_helpers.h"

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/os/os.h"
#include "core/version.h"
#include "editor/export/editor_export_preset.h"
#include "editor/file_system/editor_paths.h"
#include "editor/settings/editor_settings.h"

static String _get_android_sdk_path() {
	String sdk_path = EDITOR_GET("export/android/android_sdk_path");
	if (sdk_path.is_empty()) {
		sdk_path = OS::get_singleton()->get_environment("ANDROID_HOME");
	}
	if (sdk_path.is_empty()) {
		sdk_path = OS::get_singleton()->get_environment("ANDROID_SDK_ROOT");
	}
	if (sdk_path.is_empty() && EditorPaths::get_singleton()) {
		sdk_path = EditorPaths::get_singleton()->get_default_android_sdk_path();
	}
	return sdk_path;
}

static String _get_java_sdk_path() {
	String java_path = EDITOR_GET("export/android/java_sdk_path");
	if (java_path.is_empty()) {
		java_path = OS::get_singleton()->get_environment("JAVA_HOME");
	}
	if (java_path.is_empty() && EditorPaths::get_singleton()) {
		java_path = EditorPaths::get_singleton()->get_default_java_sdk_path();
	}
	return java_path;
}

String AndroidExportSDKHelper::get_adb_path() {
	String sdk_path = _get_android_sdk_path();
	if (sdk_path.is_empty()) {
		return String();
	}
#ifdef WINDOWS_ENABLED
	return sdk_path.path_join("platform-tools/adb.exe");
#else
	return sdk_path.path_join("platform-tools/adb");
#endif
}

String AndroidExportSDKHelper::get_keytool_path() {
	String java_path = _get_java_sdk_path();
	if (java_path.is_empty()) {
		return String();
	}
#ifdef WINDOWS_ENABLED
	return java_path.path_join("bin/keytool.exe");
#else
	return java_path.path_join("bin/keytool");
#endif
}

String AndroidExportSDKHelper::get_java_path() {
	String java_path = _get_java_sdk_path();
	if (java_path.is_empty()) {
		return String();
	}
#ifdef WINDOWS_ENABLED
	return java_path.path_join("bin/java.exe");
#else
	return java_path.path_join("bin/java");
#endif
}

String AndroidExportSDKHelper::get_apksigner_path(int p_target_sdk, bool p_check_executes) {
	String sdk_path = _get_android_sdk_path();
	if (sdk_path.is_empty()) {
		return String();
	}
	String build_tools = sdk_path.path_join("build-tools");
	Ref<DirAccess> da = DirAccess::open(build_tools);
	if (da.is_null()) {
		return String();
	}
#ifdef WINDOWS_ENABLED
	const String exe_name = "apksigner.bat";
#else
	const String exe_name = "apksigner";
#endif
	String best_path;
	da->list_dir_begin();
	String dir = da->get_next();
	while (!dir.is_empty()) {
		if (da->current_is_dir() && !dir.begins_with(".")) {
			String cand = build_tools.path_join(dir).path_join(exe_name);
			if (FileAccess::exists(cand)) {
				best_path = cand;
			}
		}
		dir = da->get_next();
	}
	da->list_dir_end();
	return best_path;
}

bool AndroidExportSDKHelper::is_android_sdk_setup(String *r_error) {
	String adb = get_adb_path();
	if (adb.is_empty() || !FileAccess::exists(adb)) {
		if (r_error) {
			*r_error += "Android SDK path is not configured or missing platform-tools/adb.\n";
		}
		return false;
	}
	return true;
}

bool AndroidExportSDKHelper::is_java_sdk_setup(String *r_error) {
	String java = get_java_path();
	if (java.is_empty() || !FileAccess::exists(java)) {
		if (r_error) {
			*r_error += "Java SDK path is not configured or missing bin/java.\n";
		}
		return false;
	}
	return true;
}

void AndroidExportSDKHelper::create_editor_debug_keystore_if_needed() {
	if (!EditorPaths::get_singleton()) {
		return;
	}
	String keystore = EditorPaths::get_singleton()->get_debug_keystore_path();
	if (FileAccess::exists(keystore)) {
		return;
	}
	String keytool = get_keytool_path();
	if (keytool.is_empty() || !FileAccess::exists(keytool)) {
		return;
	}
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	if (da.is_valid()) {
		da->make_dir_recursive(keystore.get_base_dir());
	}
	List<String> args = {
		"-keyalg", "RSA", "-genkeypair", "-alias", DEFAULT_ANDROID_KEYSTORE_DEBUG_USER,
		"-keypass", DEFAULT_ANDROID_KEYSTORE_DEBUG_PASSWORD, "-keystore", keystore,
		"-storepass", DEFAULT_ANDROID_KEYSTORE_DEBUG_PASSWORD, "-dname", "CN=Android Debug,O=Android,C=US",
		"-validity", "9999", "-deststoretype", "pkcs12"
	};
	OS::get_singleton()->execute(keytool, args);
}

String AndroidExportTemplateHelper::get_android_build_directory(const Ref<EditorExportPreset> &p_preset) {
	if (p_preset.is_valid()) {
		String build_dir = p_preset->get("gradle_build/android_source_template");
		if (!build_dir.is_empty()) {
			return build_dir;
		}
	}
	return "res://android/build";
}

String AndroidExportTemplateHelper::get_android_source_zip(const Ref<EditorExportPreset> &p_preset) {
	if (p_preset.is_valid()) {
		String zip = p_preset->get("gradle_build/android_source_template");
		if (!zip.is_empty()) {
			return zip;
		}
	}
	if (!EditorPaths::get_singleton()) {
		return String();
	}
	return EditorPaths::get_singleton()->get_export_templates_dir().path_join(GODOT_VERSION_FULL_CONFIG).path_join("android_source.zip");
}

String AndroidExportTemplateHelper::get_android_template_identifier(const Ref<EditorExportPreset> &p_preset) {
	return GODOT_VERSION_FULL_CONFIG;
}

bool AndroidExportTemplateHelper::is_android_template_installed(const Ref<EditorExportPreset> &p_preset) {
	return DirAccess::exists(get_android_build_directory(p_preset));
}

bool AndroidExportTemplateHelper::is_android_build_version_valid(const Ref<EditorExportPreset> &p_preset) {
	String version_file = get_android_build_directory(p_preset).path_join(".build_version");
	if (!FileAccess::exists(version_file)) {
		return false;
	}
	String contents = FileAccess::get_file_as_string(version_file).strip_edges();
	return contents == get_android_template_identifier(p_preset);
}
