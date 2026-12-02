/**************************************************************************/
/*  android_export_helpers.h                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/object/ref_counted.h"
#include "core/string/ustring.h"

class EditorExportPreset;

inline const String DEFAULT_ANDROID_KEYSTORE_DEBUG_USER = "androiddebugkey";
inline const String DEFAULT_ANDROID_KEYSTORE_DEBUG_PASSWORD = "android";

class AndroidExportSDKHelper {
public:
	constexpr static const int DEFAULT_MIN_SDK_VERSION = 24;
	constexpr static const int VULKAN_MIN_SDK_VERSION = 29;
	constexpr static const int DEFAULT_TARGET_SDK_VERSION = 36;
	constexpr static const int DEFAULT_JAVA_VERSION = 17;

	static bool is_android_sdk_setup(String *r_error = nullptr);
	static bool is_java_sdk_setup(String *r_error = nullptr);
	static String get_keytool_path();
	static String get_java_path();
	static String get_adb_path();
	static String get_apksigner_path(int p_target_sdk = -1, bool p_check_executes = false);
	static void create_editor_debug_keystore_if_needed();
};

class AndroidExportTemplateHelper {
public:
	static String get_android_build_directory(const Ref<EditorExportPreset> &p_preset);
	static String get_android_source_zip(const Ref<EditorExportPreset> &p_preset);
	static String get_android_template_identifier(const Ref<EditorExportPreset> &p_preset);
	static bool is_android_template_installed(const Ref<EditorExportPreset> &p_preset);
	static bool is_android_build_version_valid(const Ref<EditorExportPreset> &p_preset);
};
