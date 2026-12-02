/**************************************************************************/
/*  display_server_headless.cpp                                           */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "display_server_headless.h"

#include "core/input/input.h"
#include "core/input/input_event.h"
#include "servers/display/native_menu.h"
#include "servers/rendering/dummy/rasterizer_dummy.h"

#ifdef RD_ENABLED
#include "servers/rendering/renderer_rd/renderer_compositor_rd.h"
#include "servers/rendering/rendering_context_driver.h"
#include "servers/rendering/rendering_device.h"

#ifdef VULKAN_ENABLED
extern RenderingContextDriver *rendering_context_driver_vulkan_create();
#endif
#ifdef D3D12_ENABLED
extern RenderingContextDriver *rendering_context_driver_d3d12_create();
#endif
#endif // RD_ENABLED

DisplayServer *DisplayServerHeadless::create_func(const String &p_rendering_driver, DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Vector2i *p_position, const Vector2i &p_resolution, int p_screen, DisplayServerEnums::Context p_context, int64_t p_parent_window, Error &r_error) {
	const String driver_name = p_rendering_driver.to_lower();

	if (driver_name.is_empty() || driver_name == "dummy") {
		r_error = OK;
		RasterizerDummy::make_current();
		return memnew(DisplayServerHeadless());
	}

#ifdef RD_ENABLED
	RenderingContextDriver *rendering_context = nullptr;
	bool recognized_rd_driver = false;

#ifdef VULKAN_ENABLED
	if (driver_name == "vulkan") {
		recognized_rd_driver = true;
		rendering_context = rendering_context_driver_vulkan_create();
	}
#endif
#ifdef D3D12_ENABLED
	if (!recognized_rd_driver && driver_name == "d3d12") {
		recognized_rd_driver = true;
		rendering_context = rendering_context_driver_d3d12_create();
	}
#endif
#ifdef METAL_ENABLED
	if (!recognized_rd_driver && driver_name == "metal") {
		recognized_rd_driver = true;
		ERR_PRINT("DisplayServerHeadless: Surfaceless Metal driver is not implemented.");
		r_error = ERR_UNAVAILABLE;
		return nullptr;
	}
#endif

	if (recognized_rd_driver) {
		if (rendering_context == nullptr) {
			ERR_PRINT(vformat("DisplayServerHeadless: Failed to allocate '%s' rendering context.", driver_name));
			r_error = ERR_CANT_CREATE;
			return nullptr;
		}

		Error err = rendering_context->initialize();
		if (err != OK) {
			memdelete(rendering_context);
			ERR_PRINT(vformat("DisplayServerHeadless: Failed to initialize '%s' rendering context (err=%d).", driver_name, int(err)));
			r_error = err;
			return nullptr;
		}

		RenderingDevice *rendering_device = memnew(RenderingDevice);
		err = rendering_device->initialize(rendering_context, DisplayServerEnums::INVALID_WINDOW_ID);
		if (err != OK) {
			memdelete(rendering_device);
			memdelete(rendering_context);
			ERR_PRINT(vformat("DisplayServerHeadless: Failed to initialize '%s' RenderingDevice (err=%d).", driver_name, int(err)));
			r_error = err;
			return nullptr;
		}

		print_verbose(vformat("DisplayServerHeadless: Initialized surfaceless '%s' RenderingDevice on %s (%s).", driver_name, rendering_device->get_device_name(), rendering_device->get_device_vendor_name()));

		RendererCompositorRD::make_current();
		r_error = OK;
		return memnew(DisplayServerHeadless(rendering_context, rendering_device));
	}
#endif // RD_ENABLED

	WARN_PRINT(vformat("DisplayServerHeadless: Rendering driver '%s' is not supported in headless mode; falling back to 'dummy'.", p_rendering_driver));
	r_error = OK;
	RasterizerDummy::make_current();
	return memnew(DisplayServerHeadless());
}

void DisplayServerHeadless::_dispatch_input_events(const Ref<InputEvent> &p_event) {
	static_cast<DisplayServerHeadless *>(get_singleton())->_dispatch_input_event(p_event);
}

void DisplayServerHeadless::_dispatch_input_event(const Ref<InputEvent> &p_event) {
	if (input_event_callback.is_valid()) {
		input_event_callback.call(p_event);
	}
}

void DisplayServerHeadless::process_events() {
	Input::get_singleton()->flush_buffered_events();
}

#ifdef RD_ENABLED
DisplayServerHeadless::DisplayServerHeadless(RenderingContextDriver *p_rendering_context, RenderingDevice *p_rendering_device) :
		rendering_context(p_rendering_context),
		rendering_device(p_rendering_device) {
	native_menu = memnew(NativeMenu);
	Input::get_singleton()->set_event_dispatch_function(_dispatch_input_events);
}
#endif

DisplayServerHeadless::DisplayServerHeadless() {
	native_menu = memnew(NativeMenu);
	Input::get_singleton()->set_event_dispatch_function(_dispatch_input_events);
}

DisplayServerHeadless::~DisplayServerHeadless() {
#ifdef RD_ENABLED
	if (rendering_device) {
		rendering_device->make_current();
		memdelete(rendering_device);
		rendering_device = nullptr;
	}
	if (rendering_context) {
		memdelete(rendering_context);
		rendering_context = nullptr;
	}
#endif
	if (native_menu) {
		memdelete(native_menu);
		native_menu = nullptr;
	}
}
