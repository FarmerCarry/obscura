/**************************************************************************/
/*  gridmap_service.h                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#pragma once

#include "authoring/core/authoring_service.h"

class GridMapService : public AuthoringService {
public:
	virtual String get_domain() const override { return "gridmap"; }
	virtual Vector<AuthoringCommandSpec> get_command_specs() const override;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) override;
};

void register_gridmap_service();
