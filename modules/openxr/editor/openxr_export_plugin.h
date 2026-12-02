/**************************************************************************/
/*  openxr_export_plugin.h                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "editor/export/editor_export_plugin.h"

class OpenXRExportPlugin : public EditorExportPlugin {
	GDCLASS(OpenXRExportPlugin, EditorExportPlugin)

public:
	virtual String get_name() const override { return "OpenXRExportPlugin"; }
	virtual bool supports_platform(const Ref<EditorExportPlatform> &p_export_platform) const override;
	virtual PackedStringArray get_android_dependencies(const Ref<EditorExportPlatform> &p_export_platform, bool p_debug) const override;

protected:
	virtual String _get_export_option_warning(const Ref<EditorExportPlatform> &p_export_platform, const String &p_option_name) const override;

	virtual PackedStringArray _get_export_features(const Ref<EditorExportPlatform> &p_export_platform, bool p_debug) const override;
	virtual String get_android_manifest_element_contents(const Ref<EditorExportPlatform> &p_export_platform, bool p_debug) const override;
	virtual String get_android_manifest_activity_element_contents(const Ref<EditorExportPlatform> &p_export_platform, bool p_debug) const override;

private:
	bool is_openxr_mode() const;
	bool is_spatial_container_enabled() const;
};
