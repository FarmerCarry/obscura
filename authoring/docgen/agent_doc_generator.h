/**************************************************************************/
/*  agent_doc_generator.h                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "core/error/error_list.h"
#include "core/string/ustring.h"

class AgentDocGenerator {
public:
	// Introspects live ClassDB (API_CORE) and AuthoringServiceRegistry (system.schema)
	// and emits progressive-disclosure machine docs under p_output_dir:
	//   - index.json
	//   - commands/<domain>.md
	//   - classes/<category>.md
	//   - templates.md
	//   - errors.md
	static Error generate(const String &p_output_dir);
};
