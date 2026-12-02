/**************************************************************************/
/*  filesystem_service.h                                                  */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"

class FileSystemService : public AuthoringService {
	AuthoringOpResult _do_move(const String &p_from_raw, const String &p_to_raw, bool p_overwrite, AuthoringContext &p_ctx);

	AuthoringOpResult _cmd_move(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_rename(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_remove(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_duplicate(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_deps(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_owners(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_fix_deps(const Dictionary &p_args, AuthoringContext &p_ctx);
	AuthoringOpResult _cmd_orphans(const Dictionary &p_args, AuthoringContext &p_ctx);

public:
	virtual String get_domain() const override { return "fs"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
};

void register_filesystem_service();
