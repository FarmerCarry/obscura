/**************************************************************************/
/*  doc_registry.h                                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "editor/doc/doc_tools.h"

class DocRegistry {
	static inline DocTools *doc = nullptr;
	static inline DocTools *ext_doc = nullptr;

public:
	static void generate_doc(bool p_use_cache = false, bool p_use_script_cache = false);
	static void cleanup_doc();

	static DocTools *get_doc_data();
	static DocData::ClassDoc *get_doc(const String &p_class_name);
	static void add_doc(const DocData::ClassDoc &p_class_doc);
	static void remove_doc(const String &p_class_name);
	static void remove_script_doc_by_path(const String &p_path);
	static bool has_doc(const String &p_class_name);

	static void load_xml_buffer(const uint8_t *p_buffer, int p_size);
	static void remove_class(const String &p_class);

	static void init_gdext_pointers();
};
