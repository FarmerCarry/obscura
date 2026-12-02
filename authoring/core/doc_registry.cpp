/**************************************************************************/
/*  doc_registry.cpp                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "doc_registry.h"

#include "core/extension/gdextension.h"
#include "editor/doc/doc_data_compressed.gen.h"

void DocRegistry::generate_doc(bool p_use_cache, bool p_use_script_cache) {
	if (!doc) {
		doc = memnew(DocTools);
	}
	doc->generate();

	DocTools compdoc;
	compdoc.load_compressed(_doc_data_compressed, _doc_data_compressed_size, _doc_data_uncompressed_size);
	doc->merge_from(compdoc);

	if (ext_doc) {
		doc->merge_from(*ext_doc);
	}
}

void DocRegistry::cleanup_doc() {
	if (doc) {
		memdelete(doc);
		doc = nullptr;
	}
	if (ext_doc) {
		memdelete(ext_doc);
		ext_doc = nullptr;
	}
}

DocTools *DocRegistry::get_doc_data() {
	if (!doc) {
		generate_doc(false, false);
	}
	return doc;
}

bool DocRegistry::has_doc(const String &p_class_name) {
	return get_doc(p_class_name) != nullptr;
}

DocData::ClassDoc *DocRegistry::get_doc(const String &p_class_name) {
	return get_doc_data()->class_list.getptr(p_class_name);
}

void DocRegistry::add_doc(const DocData::ClassDoc &p_class_doc) {
	if (!doc) {
		doc = memnew(DocTools);
	}
	doc->add_doc(p_class_doc);
}

void DocRegistry::remove_doc(const String &p_class_name) {
	if (doc && doc->has_doc(p_class_name)) {
		doc->remove_doc(p_class_name);
	}
}

void DocRegistry::remove_script_doc_by_path(const String &p_path) {
	if (doc) {
		doc->remove_script_doc_by_path(p_path);
	}
}

void DocRegistry::load_xml_buffer(const uint8_t *p_buffer, int p_size) {
	if (!ext_doc) {
		ext_doc = memnew(DocTools);
	}
	ext_doc->load_xml(p_buffer, p_size);

	if (doc) {
		doc->load_xml(p_buffer, p_size);
	}
}

void DocRegistry::remove_class(const String &p_class) {
	if (ext_doc && ext_doc->has_doc(p_class)) {
		ext_doc->remove_doc(p_class);
	}
	if (doc && doc->has_doc(p_class)) {
		doc->remove_doc(p_class);
	}
}

void DocRegistry::init_gdext_pointers() {
	GDExtensionEditorHelp::editor_help_load_xml_buffer = &DocRegistry::load_xml_buffer;
	GDExtensionEditorHelp::editor_help_remove_class = &DocRegistry::remove_class;
}
