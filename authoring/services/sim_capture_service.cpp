/**************************************************************************/
/*  sim_capture_service.cpp                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "authoring/services/sim_capture_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"
#include "authoring/services/debugger_service.h"
#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/input/input_event.h"
#include "core/input/input_map.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/resource_loader.h"
#include "core/math/expression.h"
#include "core/math/math_funcs.h"
#include "core/object/message_queue.h"
#include "core/object/script_language.h"
#include "core/object/worker_thread_pool.h"
#include "core/os/keyboard.h"
#include "core/os/os.h"
#include "scene/2d/node_2d.h"
#include "scene/3d/camera_3d.h"
#include "scene/3d/node_3d.h"
#include "scene/3d/visual_instance_3d.h"
#include "scene/3d/world_environment.h"
#include "scene/gui/control.h"
#include "scene/main/canvas_item.h"
#include "scene/main/node.h"
#include "scene/main/scene_tree.h"
#include "scene/main/viewport.h"
#include "scene/main/window.h"
#include "scene/resources/3d/world_3d.h"
#include "scene/resources/camera_attributes.h"
#include "scene/resources/compositor.h"
#include "scene/resources/packed_scene.h"
#include "scene/resources/world_2d.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server.h"

#ifndef PHYSICS_2D_DISABLED
#include "servers/physics_2d/direct_states/physics_direct_space_state_2d.h"
#include "servers/physics_2d/physics_server_2d.h"
#endif

#ifndef PHYSICS_3D_DISABLED
#include "servers/physics_3d/direct_states/physics_direct_space_state_3d.h"
#include "servers/physics_3d/physics_server_3d.h"
#endif

#ifndef NAVIGATION_2D_DISABLED
#include "servers/navigation_2d/navigation_server_2d.h"
#endif

#ifndef NAVIGATION_3D_DISABLED
#include "servers/navigation_3d/navigation_server_3d.h"
#endif

// ---------------------------------------------------------------------------
// Auxiliary pass shader sources (linear/sRGB-exact for Forward+ Vulkan & D3D12)
// ---------------------------------------------------------------------------

static const char *DEPTH_SHADER_CODE = R"(
shader_type spatial;
render_mode unshaded, fog_disabled, shadows_disabled, ambient_light_disabled, cull_disabled;

uniform float near_plane = 0.05;
uniform float far_plane = 100.0;

vec3 srgb_to_linear_exact(vec3 c) {
	vec3 lo = c / 12.92;
	vec3 hi = pow((c + 0.055) / 1.055, vec3(2.4));
	return mix(hi, lo, lessThanEqual(c, vec3(0.04045)));
}

void fragment() {
	float eye_z = -VERTEX.z;
	float denom = max(far_plane - near_plane, 0.0001);
	float d = clamp((eye_z - near_plane) / denom, 0.0, 1.0);
	ALBEDO = srgb_to_linear_exact(vec3(d));
	ALPHA = 1.0;
}
)";

static const char *NORMAL_SHADER_CODE = R"(
shader_type spatial;
render_mode unshaded, fog_disabled, shadows_disabled, ambient_light_disabled, cull_disabled;

vec3 srgb_to_linear_exact(vec3 c) {
	vec3 lo = c / 12.92;
	vec3 hi = pow((c + 0.055) / 1.055, vec3(2.4));
	return mix(hi, lo, lessThanEqual(c, vec3(0.04045)));
}

void fragment() {
	vec3 n = clamp(normalize(NORMAL) * 0.5 + 0.5, vec3(0.0), vec3(1.0));
	ALBEDO = srgb_to_linear_exact(n);
	ALPHA = 1.0;
}
)";

static const char *NODE_ID_3D_SHADER_CODE = R"(
shader_type spatial;
render_mode unshaded, fog_disabled, shadows_disabled, ambient_light_disabled, cull_disabled;

uniform vec3 id_srgb = vec3(0.0);

vec3 srgb_to_linear_exact(vec3 c) {
	vec3 lo = c / 12.92;
	vec3 hi = pow((c + 0.055) / 1.055, vec3(2.4));
	return mix(hi, lo, lessThanEqual(c, vec3(0.04045)));
}

void fragment() {
	ALBEDO = srgb_to_linear_exact(id_srgb);
	ALPHA = 1.0;
}
)";

static const char *NODE_ID_2D_SHADER_CODE = R"(
shader_type canvas_item;
render_mode unshaded, blend_mix;

uniform vec3 id_srgb = vec3(0.0);

void fragment() {
	if (COLOR.a <= 0.05) {
		discard;
	}
	COLOR = vec4(id_srgb, 1.0);
}
)";

// ---------------------------------------------------------------------------
// RAII Guard to save & restore all Viewport / World3D / Camera3D / Material state
// ---------------------------------------------------------------------------

namespace {

struct SavedGeom3D {
	GeometryInstance3D *node = nullptr;
	Ref<Material> material_override;
	Ref<Material> material_overlay;
};

struct SavedCanvas2D {
	CanvasItem *node = nullptr;
	Ref<Material> material;
	bool use_parent_material = false;
};

struct AuxiliaryPassGuard {
	SubViewport *vp = nullptr;
	Ref<World3D> world3d;
	Camera3D *cam3d = nullptr;

	// Viewport state
	Viewport::MSAA saved_msaa_3d = Viewport::MSAA_DISABLED;
	Viewport::MSAA saved_msaa_2d = Viewport::MSAA_DISABLED;
	Viewport::ScreenSpaceAA saved_ssaa = Viewport::SCREEN_SPACE_AA_DISABLED;
	bool saved_taa = false;
	bool saved_debanding = false;
	bool saved_hdr_2d = false;
	bool saved_transparent_bg = false;
	uint32_t saved_canvas_cull_mask = 0xffffffff;
	float saved_scaling_3d_scale = 1.0f;

	// RenderingServer default clear color (used by 2D-only viewports)
	Color saved_clear_color;
	bool clear_color_saved = false;

	// World3D state
	Ref<Environment> saved_world_env;
	Ref<Environment> saved_world_fallback_env;
	Ref<CameraAttributes> saved_world_cam_attrs;
	Ref<Compositor> saved_world_compositor;

	// Camera3D state
	Ref<Environment> saved_cam_env;
	Ref<CameraAttributes> saved_cam_attrs;
	Ref<Compositor> saved_cam_compositor;

	// Node materials
	Vector<SavedGeom3D> saved_geoms;
	Vector<SavedCanvas2D> saved_canvas;

	explicit AuxiliaryPassGuard(SubViewport *p_vp) :
			vp(p_vp) {
		if (!vp) {
			return;
		}
		saved_msaa_3d = vp->get_msaa_3d();
		saved_msaa_2d = vp->get_msaa_2d();
		saved_ssaa = vp->get_screen_space_aa();
		saved_taa = vp->is_using_taa();
		saved_debanding = vp->is_using_debanding();
		saved_hdr_2d = vp->is_using_hdr_2d();
		saved_transparent_bg = vp->has_transparent_background();
		saved_canvas_cull_mask = vp->get_canvas_cull_mask();
		saved_scaling_3d_scale = vp->get_scaling_3d_scale();

		if (RenderingServer::get_singleton()) {
			saved_clear_color = RenderingServer::get_singleton()->get_default_clear_color();
			clear_color_saved = true;
		}

		world3d = vp->find_world_3d();
		if (world3d.is_valid()) {
			saved_world_env = world3d->get_environment();
			saved_world_fallback_env = world3d->get_fallback_environment();
			saved_world_cam_attrs = world3d->get_camera_attributes();
			saved_world_compositor = world3d->get_compositor();
		}

		cam3d = vp->get_camera_3d();
		if (cam3d) {
			saved_cam_env = cam3d->get_environment();
			saved_cam_attrs = cam3d->get_attributes();
			saved_cam_compositor = cam3d->get_compositor();
		}
	}

	void apply_clean_environment(const Color &p_bg_color, bool p_hide_2d_canvas, const Ref<Environment> &p_reusable_env = Ref<Environment>()) {
		if (!vp) {
			return;
		}
		vp->set_msaa_3d(Viewport::MSAA_DISABLED);
		vp->set_msaa_2d(Viewport::MSAA_DISABLED);
		vp->set_screen_space_aa(Viewport::SCREEN_SPACE_AA_DISABLED);
		vp->set_use_taa(false);
		vp->set_use_debanding(false);
		vp->set_use_hdr_2d(false);
		vp->set_transparent_background(false);
		vp->set_scaling_3d_scale(1.0f);
		if (p_hide_2d_canvas) {
			vp->set_canvas_cull_mask(0);
		}

		if (RenderingServer::get_singleton()) {
			RenderingServer::get_singleton()->set_default_clear_color(p_bg_color);
		}

		Ref<Environment> flat_env = p_reusable_env;
		if (flat_env.is_null()) {
			flat_env.instantiate();
			flat_env->set_background(Environment::BG_COLOR);
			flat_env->set_bg_energy_multiplier(1.0f);
			flat_env->set_ambient_source(Environment::AMBIENT_SOURCE_DISABLED);
			flat_env->set_reflection_source(Environment::REFLECTION_SOURCE_DISABLED);
			flat_env->set_tonemapper(Environment::TONE_MAPPER_LINEAR);
			flat_env->set_tonemap_exposure(1.0f);
			flat_env->set_tonemap_white(1.0f);
			flat_env->set_glow_enabled(false);
			flat_env->set_fog_enabled(false);
			flat_env->set_volumetric_fog_enabled(false);
			flat_env->set_ssao_enabled(false);
			flat_env->set_ssil_enabled(false);
			flat_env->set_sdfgi_enabled(false);
			flat_env->set_ssr_enabled(false);
			flat_env->set_adjustment_enabled(false);
		}
		flat_env->set_bg_color(p_bg_color);

		if (world3d.is_valid()) {
			world3d->set_environment(flat_env);
			world3d->set_fallback_environment(flat_env);
			world3d->set_camera_attributes(Ref<CameraAttributes>());
			world3d->set_compositor(Ref<Compositor>());
		}
		if (cam3d) {
			cam3d->set_environment(Ref<Environment>());
			cam3d->set_attributes(Ref<CameraAttributes>());
			cam3d->set_compositor(Ref<Compositor>());
		}
	}

	void switch_environment_bg(const Color &p_bg_color, bool p_hide_2d_canvas, const Ref<Environment> &p_env) {
		if (!vp) {
			return;
		}
		vp->set_canvas_cull_mask(p_hide_2d_canvas ? 0 : saved_canvas_cull_mask);
		if (RenderingServer::get_singleton()) {
			RenderingServer::get_singleton()->set_default_clear_color(p_bg_color);
		}
		if (p_env.is_valid()) {
			p_env->set_bg_color(p_bg_color);
		}
	}

	void save_geom(GeometryInstance3D *p_geom) {
		SavedGeom3D sg;
		sg.node = p_geom;
		sg.material_override = p_geom->get_material_override();
		sg.material_overlay = p_geom->get_material_overlay();
		saved_geoms.push_back(sg);
	}

	void save_canvas_item(CanvasItem *p_ci) {
		SavedCanvas2D sc;
		sc.node = p_ci;
		sc.material = p_ci->get_material();
		sc.use_parent_material = p_ci->get_use_parent_material();
		saved_canvas.push_back(sc);
	}

	~AuxiliaryPassGuard() {
		for (int i = saved_geoms.size() - 1; i >= 0; i--) {
			if (saved_geoms[i].node) {
				saved_geoms[i].node->set_material_override(saved_geoms[i].material_override);
				saved_geoms[i].node->set_material_overlay(saved_geoms[i].material_overlay);
			}
		}
		for (int i = saved_canvas.size() - 1; i >= 0; i--) {
			if (saved_canvas[i].node) {
				saved_canvas[i].node->set_material(saved_canvas[i].material);
				saved_canvas[i].node->set_use_parent_material(saved_canvas[i].use_parent_material);
			}
		}
		if (cam3d) {
			cam3d->set_environment(saved_cam_env);
			cam3d->set_attributes(saved_cam_attrs);
			cam3d->set_compositor(saved_cam_compositor);
		}
		if (world3d.is_valid()) {
			world3d->set_environment(saved_world_env);
			world3d->set_fallback_environment(saved_world_fallback_env);
			world3d->set_camera_attributes(saved_world_cam_attrs);
			world3d->set_compositor(saved_world_compositor);
		}
		if (clear_color_saved && RenderingServer::get_singleton()) {
			RenderingServer::get_singleton()->set_default_clear_color(saved_clear_color);
		}
		if (vp) {
			vp->set_msaa_3d(saved_msaa_3d);
			vp->set_msaa_2d(saved_msaa_2d);
			vp->set_screen_space_aa(saved_ssaa);
			vp->set_use_taa(saved_taa);
			vp->set_use_debanding(saved_debanding);
			vp->set_use_hdr_2d(saved_hdr_2d);
			vp->set_transparent_background(saved_transparent_bg);
			vp->set_canvas_cull_mask(saved_canvas_cull_mask);
			vp->set_scaling_3d_scale(saved_scaling_3d_scale);
		}
	}
};

void _collect_visible_renderables_recursive(Node *p_node, Vector<GeometryInstance3D *> &r_geoms, Vector<CanvasItem *> &r_canvas) {
	if (!p_node) {
		return;
	}
	if (GeometryInstance3D *g = Object::cast_to<GeometryInstance3D>(p_node)) {
		if (g->is_visible_in_tree()) {
			r_geoms.push_back(g);
		}
	}
	if (CanvasItem *ci = Object::cast_to<CanvasItem>(p_node)) {
		if (ci->is_visible_in_tree()) {
			r_canvas.push_back(ci);
		}
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		_collect_visible_renderables_recursive(p_node->get_child(i), r_geoms, r_canvas);
	}
}

struct MaskEntry {
	uint32_t id = 0;
	uint8_t r = 0;
	uint8_t g = 0;
	uint8_t b = 0;
	String path;
	String class_name;
	String domain; // "3d" | "2d"
	int64_t pixel_count = 0;
	int min_x = INT32_MAX;
	int min_y = INT32_MAX;
	int max_x = -1;
	int max_y = -1;
};

struct CaptureJob {
	String kind; // "rgb" | "depth" | "normal" | "node_id_mask"
	String out_path;
	Ref<Image> image;

	// Pass-specific metadata populated on main thread before worker phase.
	float depth_near = 0.05f;
	float depth_far = 100.0f;
	bool has_3d_camera = false;
	Vector<MaskEntry> mask_entries;

	// Sub-stage timings (usec).
	uint64_t gpu_t0_usec = 0;
	uint64_t gpu_readback_usec = 0;
	uint64_t encode_t0_usec = 0;
	uint64_t encode_usec = 0;
	uint64_t stats_t0_usec = 0;
	uint64_t stats_usec = 0;

	// Worker outputs (plain POD + String error, zero shared Dictionary mutation).
	bool ok = false;
	String error_msg;
	int width = 0;
	int height = 0;
	int64_t non_black_pixels = 0;
	double mean_luma = 0.0;
	float min_depth = 1.0f;
	float max_depth = 1.0f;
	int64_t geometry_pixels = 0;
	int64_t background_pixels = 0;
	int64_t unmatched_pixels = 0;
};

void _process_capture_job_worker(void *p_userdata, uint32_t p_index) {
	CaptureJob *jobs = static_cast<CaptureJob *>(p_userdata);
	CaptureJob &job = jobs[p_index];

	if (job.image.is_null() || job.image->is_empty()) {
		job.ok = false;
		job.error_msg = job.kind + " pass readback returned empty image.";
		return;
	}

	if (job.kind == "node_id_mask") {
		if (job.image->get_format() != Image::FORMAT_RGBA8) {
			job.image->convert(Image::FORMAT_RGBA8);
		}
	} else {
		if (job.image->get_format() != Image::FORMAT_RGBA8 && job.image->get_format() != Image::FORMAT_RGB8) {
			job.image->convert(Image::FORMAT_RGBA8);
		}
	}

	OS *os = OS::get_singleton();

	// 1. Fast lossless PNG encode (PNG_IMAGE_FLAG_FAST) + write to disk.
	job.encode_t0_usec = os ? os->get_ticks_usec() : 0;
	Vector<uint8_t> png_buf = job.image->_save_png_to_buffer(true);
	if (!png_buf.is_empty()) {
		Error ferr = OK;
		Ref<FileAccess> f = FileAccess::open(job.out_path, FileAccess::WRITE, &ferr);
		if (ferr != OK || f.is_null()) {
			job.ok = false;
			job.error_msg = vformat("Failed to open '%s' for PNG write (err=%d).", job.out_path, (int)ferr);
			job.encode_usec = os ? (os->get_ticks_usec() - job.encode_t0_usec) : 0;
			return;
		}
		f->store_buffer(png_buf.ptr(), png_buf.size());
		f->close();
	} else {
		Error err = job.image->save_png(job.out_path);
		if (err != OK) {
			job.ok = false;
			job.error_msg = vformat("Failed to save %s PNG to '%s' (err=%d).", job.kind, job.out_path, (int)err);
			job.encode_usec = os ? (os->get_ticks_usec() - job.encode_t0_usec) : 0;
			return;
		}
	}
	job.encode_usec = os ? (os->get_ticks_usec() - job.encode_t0_usec) : 0;

	// 2. Direct scanline pointer stats (zero get_pixel() calls, zero buffer copies).
	job.stats_t0_usec = os ? os->get_ticks_usec() : 0;
	job.width = job.image->get_width();
	job.height = job.image->get_height();
	const int64_t pixel_count = int64_t(job.width) * int64_t(job.height);
	const uint8_t *ptr = job.image->ptr();

	if (job.kind == "rgb") {
		const int stride = (job.image->get_format() == Image::FORMAT_RGBA8) ? 4 : 3;
		int64_t non_black = 0;
		double luma_raw_sum = 0.0;
		if (ptr && job.image->get_data_size() >= pixel_count * stride) {
			for (int64_t i = 0; i < pixel_count; i++) {
				const uint8_t *px = ptr + i * stride;
				const uint8_t r = px[0];
				const uint8_t g = px[1];
				const uint8_t b = px[2];
				luma_raw_sum += 0.2126 * double(r) + 0.7152 * double(g) + 0.0722 * double(b);
				if (r > 1 || g > 1 || b > 1) {
					non_black++;
				}
			}
		}
		job.non_black_pixels = non_black;
		job.mean_luma = (pixel_count > 0) ? (luma_raw_sum / (255.0 * double(pixel_count))) : 0.0;
	} else if (job.kind == "depth") {
		const int stride = (job.image->get_format() == Image::FORMAT_RGBA8) ? 4 : 3;
		int64_t geometry_pixels = 0;
		float min_d = 1.0f;
		float max_d = 1.0f;
		if (ptr && job.image->get_data_size() >= pixel_count * stride) {
			uint8_t min_byte = 255;
			uint8_t max_byte = 0;
			for (int64_t i = 0; i < pixel_count; i++) {
				const uint8_t r = ptr[i * stride];
				if (r <= 253) {
					geometry_pixels++;
					if (r < min_byte) {
						min_byte = r;
					}
					if (r > max_byte) {
						max_byte = r;
					}
				}
			}
			if (geometry_pixels > 0) {
				min_d = float(min_byte) / 255.0f;
				max_d = float(max_byte) / 255.0f;
			}
		}
		job.geometry_pixels = geometry_pixels;
		job.min_depth = min_d;
		job.max_depth = max_d;
	} else if (job.kind == "node_id_mask") {
		int64_t background_pixels = 0;
		int64_t unmatched_pixels = 0;
		const uint32_t entry_count = (uint32_t)job.mask_entries.size();
		MaskEntry *entries_ptr = job.mask_entries.ptrw();
		if (ptr && job.image->get_data_size() >= pixel_count * 4) {
			for (int y = 0; y < job.height; y++) {
				const uint8_t *row = ptr + (size_t(y) * size_t(job.width) * 4);
				for (int x = 0; x < job.width; x++) {
					const uint8_t r = row[x * 4 + 0];
					const uint8_t g = row[x * 4 + 1];
					const uint8_t b = row[x * 4 + 2];
					const uint32_t id = (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
					if (id == 0) {
						background_pixels++;
					} else if (id <= entry_count) {
						MaskEntry &e = entries_ptr[id - 1];
						e.pixel_count++;
						if (x < e.min_x) {
							e.min_x = x;
						}
						if (y < e.min_y) {
							e.min_y = y;
						}
						if (x > e.max_x) {
							e.max_x = x;
						}
						if (y > e.max_y) {
							e.max_y = y;
						}
					} else {
						unmatched_pixels++;
					}
				}
			}
		}
		job.background_pixels = background_pixels;
		job.unmatched_pixels = unmatched_pixels;
	}

	job.stats_usec = os ? (os->get_ticks_usec() - job.stats_t0_usec) : 0;
	job.ok = true;
}

bool _rd_can_capture_timestamps(int &r_budget) {
	r_budget = 0;
	if (!RD::get_singleton() || !RenderingServer::get_singleton()) {
		return false;
	}
	if (!RenderingServer::get_singleton()->is_on_render_thread()) {
		return false;
	}
	int max_q = 0;
	if (ProjectSettings::get_singleton() && ProjectSettings::get_singleton()->has_setting("debug/settings/profiler/max_timestamp_query_elements")) {
		max_q = (int)ProjectSettings::get_singleton()->get_setting("debug/settings/profiler/max_timestamp_query_elements");
	}
	if (max_q < 16) {
		return false;
	}
	r_budget = max_q - 8;
	return true;
}

void _rd_emit_timestamp(const String &p_name, int &r_emitted, int p_budget) {
	if (p_budget <= 0 || r_emitted >= p_budget) {
		return;
	}
	if (RD::get_singleton() && RenderingServer::get_singleton() && RenderingServer::get_singleton()->is_on_render_thread()) {
		RD::get_singleton()->capture_timestamp(p_name);
		r_emitted++;
	}
}

void _harvest_rd_timestamps(Dictionary &r_gpu_timestamps) {
	RD *rd = RD::get_singleton();
	if (!rd || !RenderingServer::get_singleton() || !RenderingServer::get_singleton()->is_on_render_thread()) {
		return;
	}
	uint32_t count = rd->get_captured_timestamps_count();
	if (count == 0) {
		return;
	}
	uint64_t base_gpu_ns = rd->get_captured_timestamp_gpu_time(0);
	uint64_t frame_idx = rd->get_captured_timestamps_frame();
	for (uint32_t i = 0; i < count; i++) {
		String name = rd->get_captured_timestamp_name(i);
		if (name.begins_with("sim_capture_") || name == "Viewport" || name == "End") {
			uint64_t gpu_ns = rd->get_captured_timestamp_gpu_time(i);
			uint64_t cpu_us = rd->get_captured_timestamp_cpu_time(i);
			Dictionary td;
			td["frame"] = (int64_t)frame_idx;
			td["gpu_time_ns"] = (int64_t)gpu_ns;
			td["gpu_rel_usec"] = (gpu_ns >= base_gpu_ns) ? double(gpu_ns - base_gpu_ns) / 1000.0 : 0.0;
			td["cpu_time_usec"] = (int64_t)cpu_us;
			r_gpu_timestamps[name] = td;
		}
	}
}

bool _parse_vec2(const Variant &p_val, Vector2 &r_out) {
	if (p_val.get_type() == Variant::VECTOR2) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array a = p_val;
		if (a.size() >= 2) {
			r_out = Vector2((real_t)double(a[0]), (real_t)double(a[1]));
			return true;
		}
	}
	if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y")) {
			r_out = Vector2((real_t)double(d["x"]), (real_t)double(d["y"]));
			return true;
		}
	}
	return false;
}

bool _parse_vec3(const Variant &p_val, Vector3 &r_out) {
	if (p_val.get_type() == Variant::VECTOR3) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array a = p_val;
		if (a.size() >= 3) {
			r_out = Vector3((real_t)double(a[0]), (real_t)double(a[1]), (real_t)double(a[2]));
			return true;
		}
	}
	if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y") && d.has("z")) {
			r_out = Vector3((real_t)double(d["x"]), (real_t)double(d["y"]), (real_t)double(d["z"]));
			return true;
		}
	}
	return false;
}

bool _parse_transform3d(const Variant &p_val, Transform3D &r_out) {
	if (p_val.get_type() == Variant::TRANSFORM3D) {
		r_out = p_val;
		return true;
	}
	Variant converted;
	if (ProtocolSchema::from_json_compatible(p_val, Variant::TRANSFORM3D, converted)) {
		r_out = converted;
		return true;
	}
	if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		Transform3D xf;
		Vector3 pos;
		if (d.has("position") && _parse_vec3(d["position"], pos)) {
			xf.origin = pos;
		} else if (d.has("origin") && _parse_vec3(d["origin"], pos)) {
			xf.origin = pos;
		}
		Vector3 target;
		if (d.has("look_at") && _parse_vec3(d["look_at"], target)) {
			Vector3 up = Vector3(0, 1, 0);
			if (d.has("up")) {
				_parse_vec3(d["up"], up);
			}
			xf = xf.looking_at(target, up);
		} else if (d.has("rotation_degrees")) {
			Vector3 deg;
			if (_parse_vec3(d["rotation_degrees"], deg)) {
				xf.basis = Basis::from_euler(Vector3(Math::deg_to_rad(deg.x), Math::deg_to_rad(deg.y), Math::deg_to_rad(deg.z)));
			}
		} else if (d.has("rotation")) {
			Vector3 rad;
			if (_parse_vec3(d["rotation"], rad)) {
				xf.basis = Basis::from_euler(rad);
			}
		}
		r_out = xf;
		return true;
	}
	return false;
}

String _relative_sim_path(Node *p_node, Node *p_root) {
	if (!p_node) {
		return String();
	}
	if (!p_root || p_node == p_root) {
		return ".";
	}
	if (p_node->is_inside_tree() && p_root->is_inside_tree()) {
		return String(p_root->get_path_to(p_node));
	}
	return String(p_node->get_name());
}

} // namespace

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

SimCaptureService *SimCaptureService::singleton = nullptr;

SimCaptureService::SimCaptureService() {
	singleton = this;
}

SimCaptureService::~SimCaptureService() {
	shutdown();
	if (singleton == this) {
		singleton = nullptr;
	}
}

Dictionary SimCaptureService::get_telemetry_snapshot() {
	Dictionary d;
	if (!singleton) {
		d["active"] = false;
		d["scene_path"] = String();
		d["total_ticks"] = (int64_t)0;
		d["sim_time"] = 0.0;
		d["last_step_ticks"] = (int64_t)0;
		d["last_step_physics_usec"] = (int64_t)0;
		d["last_usec_per_tick"] = 0.0;
		d["effective_tick_hz"] = 0.0;
		d["last_capture_total_usec"] = (int64_t)0;
		d["last_pass_usec"] = Dictionary();
		return d;
	}

	d["active"] = singleton->_has_live_sim();
	d["scene_path"] = singleton->current_scene_path;
	d["total_ticks"] = singleton->total_ticks;
	d["sim_time"] = singleton->sim_time;
	d["last_step_ticks"] = singleton->last_step_ticks;
	d["last_step_physics_usec"] = (int64_t)singleton->last_step_physics_usec;
	d["last_usec_per_tick"] = singleton->last_usec_per_tick;
	d["effective_tick_hz"] = (singleton->last_usec_per_tick > 0.0) ? (1000000.0 / singleton->last_usec_per_tick) : 0.0;
	d["last_capture_total_usec"] = (int64_t)singleton->last_capture_total_usec;
	d["last_pass_usec"] = singleton->last_pass_usec.duplicate();
	return d;
}

Array SimCaptureService::get_trace_events(bool p_clear) {
	Array out;
	if (!singleton) {
		return out;
	}
	for (int i = 0; i < singleton->trace_count; i++) {
		const TraceSpan &sp = singleton->trace_events[(singleton->trace_head + i) % MAX_TRACE_EVENTS];
		Dictionary ev;
		ev["name"] = sp.name;
		ev["cat"] = sp.cat;
		ev["ph"] = "X";
		ev["ts"] = (int64_t)sp.ts_usec;
		ev["dur"] = (int64_t)sp.dur_usec;
		ev["pid"] = sp.pid;
		ev["tid"] = sp.tid;
		ev["args"] = sp.args;
		out.push_back(ev);
	}
	if (p_clear) {
		singleton->trace_events.clear();
		singleton->trace_head = 0;
		singleton->trace_count = 0;
	}
	return out;
}

void SimCaptureService::_record_trace_span(const String &p_name, const String &p_cat, uint64_t p_ts_usec, uint64_t p_dur_usec, const Dictionary &p_args, int64_t p_tid) {
	TraceSpan sp;
	sp.name = p_name;
	sp.cat = p_cat;
	sp.ts_usec = p_ts_usec;
	sp.dur_usec = p_dur_usec;
	sp.pid = OS::get_singleton() ? (int64_t)OS::get_singleton()->get_process_id() : (int64_t)0;
	sp.tid = p_tid;
	sp.args = p_args;

	if (trace_events.size() < MAX_TRACE_EVENTS) {
		trace_events.resize(MAX_TRACE_EVENTS);
	}
	if (trace_count < MAX_TRACE_EVENTS) {
		int idx = (trace_head + trace_count) % MAX_TRACE_EVENTS;
		trace_events.write[idx] = sp;
		trace_count++;
	} else {
		trace_events.write[trace_head] = sp;
		trace_head = (trace_head + 1) % MAX_TRACE_EVENTS;
	}
}

void SimCaptureService::shutdown() {
	_stop_sim();
	_destroy_viewport();
	_release_shaders();
	trace_events.clear();
	trace_head = 0;
	trace_count = 0;
}

void SimCaptureService::_ensure_shaders() {
	if (cached_flat_env.is_null()) {
		cached_flat_env.instantiate();
		cached_flat_env->set_background(Environment::BG_COLOR);
		cached_flat_env->set_bg_color(Color(0.0f, 0.0f, 0.0f, 1.0f));
		cached_flat_env->set_bg_energy_multiplier(1.0f);
		cached_flat_env->set_ambient_source(Environment::AMBIENT_SOURCE_DISABLED);
		cached_flat_env->set_reflection_source(Environment::REFLECTION_SOURCE_DISABLED);
		cached_flat_env->set_tonemapper(Environment::TONE_MAPPER_LINEAR);
		cached_flat_env->set_tonemap_exposure(1.0f);
		cached_flat_env->set_tonemap_white(1.0f);
		cached_flat_env->set_glow_enabled(false);
		cached_flat_env->set_fog_enabled(false);
		cached_flat_env->set_volumetric_fog_enabled(false);
		cached_flat_env->set_ssao_enabled(false);
		cached_flat_env->set_ssil_enabled(false);
		cached_flat_env->set_sdfgi_enabled(false);
		cached_flat_env->set_ssr_enabled(false);
		cached_flat_env->set_adjustment_enabled(false);
	}
	if (depth_shader.is_null()) {
		depth_shader.instantiate();
		depth_shader->set_code(DEPTH_SHADER_CODE);
		depth_material.instantiate();
		depth_material->set_shader(depth_shader);
	}
	if (normal_shader.is_null()) {
		normal_shader.instantiate();
		normal_shader->set_code(NORMAL_SHADER_CODE);
		normal_material.instantiate();
		normal_material->set_shader(normal_shader);
	}
	if (node_id_3d_shader.is_null()) {
		node_id_3d_shader.instantiate();
		node_id_3d_shader->set_code(NODE_ID_3D_SHADER_CODE);
	}
	if (node_id_2d_shader.is_null()) {
		node_id_2d_shader.instantiate();
		node_id_2d_shader->set_code(NODE_ID_2D_SHADER_CODE);
	}
}

void SimCaptureService::_release_shaders() {
	cached_flat_env.unref();
	node_id_3d_pool.clear();
	node_id_2d_pool.clear();
	depth_material.unref();
	depth_shader.unref();
	normal_material.unref();
	normal_shader.unref();
	node_id_3d_shader.unref();
	node_id_2d_shader.unref();
}

bool SimCaptureService::_has_live_sim() const {
	if (!sim_viewport || !sim_root) {
		return false;
	}
	if (ObjectDB::get_instance(sim_viewport_id) != sim_viewport) {
		return false;
	}
	if (ObjectDB::get_instance(sim_root_id) != sim_root) {
		return false;
	}
	return true;
}

void SimCaptureService::_destroy_viewport() {
	if (sim_viewport) {
		// Guard against SceneTree::finalize() having already freed sim_viewport before Main::cleanup().
		if (ObjectDB::get_instance(sim_viewport_id) == sim_viewport) {
			if (sim_viewport->get_parent()) {
				sim_viewport->get_parent()->remove_child(sim_viewport);
			}
			memdelete(sim_viewport);
			if (MessageQueue::get_singleton()) {
				MessageQueue::get_singleton()->flush();
			}
			if (RenderingServer::get_singleton()) {
				RenderingServer::get_singleton()->sync();
			}
		}
		sim_viewport = nullptr;
		sim_viewport_id = ObjectID();
	} else {
		sim_viewport_id = ObjectID();
	}
	has_captured_once = false;
}

void SimCaptureService::_stop_sim() {
	if (Input::get_singleton()) {
		Input::get_singleton()->release_pressed_events();
		Input::get_singleton()->flush_buffered_events();
	}

	// Detach & free sim_root cleanly while keeping sim_viewport warm for reuse across sim.start/sim.stop.
	if (sim_root) {
		if (ObjectDB::get_instance(sim_root_id) == sim_root) {
			if (sim_root->get_parent()) {
				sim_root->get_parent()->remove_child(sim_root);
			}
			memdelete(sim_root);
		}
		sim_root = nullptr;
		sim_root_id = ObjectID();
	} else {
		sim_root_id = ObjectID();
	}

	if (sim_viewport && ObjectDB::get_instance(sim_viewport_id) == sim_viewport) {
		while (sim_viewport->get_child_count() > 0) {
			Node *ch = sim_viewport->get_child(sim_viewport->get_child_count() - 1);
			sim_viewport->remove_child(ch);
			memdelete(ch);
		}
		sim_viewport->set_update_mode(SubViewport::UPDATE_DISABLED);
		sim_viewport->set_clear_mode(SubViewport::CLEAR_MODE_ALWAYS);
		sim_viewport->set_transparent_background(false);
		sim_viewport->set_canvas_cull_mask(0xffffffff);
		sim_viewport->set_msaa_3d(Viewport::MSAA_DISABLED);
		sim_viewport->set_msaa_2d(Viewport::MSAA_DISABLED);
		sim_viewport->set_screen_space_aa(Viewport::SCREEN_SPACE_AA_DISABLED);
		sim_viewport->set_use_taa(false);
		sim_viewport->set_use_debanding(false);
		sim_viewport->set_use_hdr_2d(false);
		sim_viewport->set_scaling_3d_scale(1.0f);
		Ref<World3D> w3 = sim_viewport->get_world_3d();
		if (w3.is_valid()) {
			w3->set_environment(Ref<Environment>());
			w3->set_fallback_environment(Ref<Environment>());
			w3->set_camera_attributes(Ref<CameraAttributes>());
			w3->set_compositor(Ref<Compositor>());
		}
	} else {
		sim_viewport = nullptr;
		sim_viewport_id = ObjectID();
		has_captured_once = false;
	}

	if (MessageQueue::get_singleton()) {
		MessageQueue::get_singleton()->flush();
	}
	if (RenderingServer::get_singleton()) {
		RenderingServer::get_singleton()->sync();
	}

	current_scene_path = String();
	total_ticks = 0;
	sim_time = 0.0;
	last_step_ticks = 0;
	last_step_physics_usec = 0;
	last_usec_per_tick = 0.0;
	last_capture_total_usec = 0;
	last_pass_usec.clear();
}

Node *SimCaptureService::_resolve_sim_node(const String &p_node_path) const {
	if (!_has_live_sim()) {
		return nullptr;
	}
	if (p_node_path.is_empty() || p_node_path == "." || p_node_path == "/") {
		return sim_root;
	}
	String path = p_node_path;
	if (path.begins_with("/root/")) {
		if (SceneTree::get_singleton() && SceneTree::get_singleton()->get_root()) {
			Node *n = SceneTree::get_singleton()->get_root()->get_node_or_null(NodePath(path));
			if (n) {
				return n;
			}
		}
	}
	Node *n = sim_root->get_node_or_null(NodePath(path));
	if (!n && path == String(sim_root->get_name())) {
		return sim_root;
	}
	return n;
}

void SimCaptureService::_inject_input_event(const Dictionary &p_input) {
	if (!Input::get_singleton()) {
		return;
	}
	String type = String(p_input.get("type", String())).to_lower();
	Ref<InputEvent> ev;

	if (type == "action_press" || type == "action_release") {
		String action = p_input.get("action", String());
		if (action.is_empty()) {
			return;
		}
		bool pressed = (type == "action_press");
		float strength = pressed ? (float)double(p_input.get("strength", 1.0)) : 0.0f;

		if (InputMap::get_singleton() && !InputMap::get_singleton()->has_action(action)) {
			InputMap::get_singleton()->add_action(action);
		}

		Ref<InputEventAction> act;
		act.instantiate();
		act->set_action(action);
		act->set_pressed(pressed);
		act->set_strength(strength);
		ev = act;
	} else if (type == "key") {
		Ref<InputEventKey> key_ev;
		key_ev.instantiate();
		Key kc = Key::NONE;
		Variant kv = p_input.get("keycode", Variant());
		if (kv.get_type() == Variant::STRING) {
			kc = find_keycode(String(kv));
		} else if (kv.get_type() == Variant::INT || kv.get_type() == Variant::FLOAT) {
			kc = (Key)(int64_t)kv;
		}
		key_ev->set_keycode(kc);
		key_ev->set_physical_keycode(kc);
		key_ev->set_pressed(bool(p_input.get("pressed", true)));
		ev = key_ev;
	} else if (type == "mouse_button") {
		Ref<InputEventMouseButton> mb;
		mb.instantiate();
		MouseButton btn = MouseButton::LEFT;
		Variant bv = p_input.get("button", Variant(1));
		if (bv.get_type() == Variant::STRING) {
			String bs = String(bv).to_lower();
			if (bs == "right") {
				btn = MouseButton::RIGHT;
			} else if (bs == "middle") {
				btn = MouseButton::MIDDLE;
			} else if (bs == "wheel_up") {
				btn = MouseButton::WHEEL_UP;
			} else if (bs == "wheel_down") {
				btn = MouseButton::WHEEL_DOWN;
			} else {
				btn = MouseButton::LEFT;
			}
		} else {
			btn = (MouseButton)(int)bv;
		}
		mb->set_button_index(btn);
		mb->set_pressed(bool(p_input.get("pressed", true)));
		Vector2 pos;
		if (p_input.has("position") && _parse_vec2(p_input["position"], pos)) {
			mb->set_position(pos);
			mb->set_global_position(pos);
		}
		ev = mb;
	} else if (type == "mouse_motion") {
		Ref<InputEventMouseMotion> mm;
		mm.instantiate();
		Vector2 pos;
		if (p_input.has("position") && _parse_vec2(p_input["position"], pos)) {
			mm->set_position(pos);
			mm->set_global_position(pos);
		}
		Vector2 rel;
		if (p_input.has("relative") && _parse_vec2(p_input["relative"], rel)) {
			mm->set_relative(rel);
			mm->set_relative_screen_position(rel);
		}
		ev = mm;
	}

	if (ev.is_valid()) {
		Input::get_singleton()->parse_input_event(ev);
		if (sim_viewport) {
			sim_viewport->push_input(ev, true);
		}
	}
}

void SimCaptureService::_sync_physics_transforms() {
#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::get_singleton()) {
		PhysicsServer3D::get_singleton()->sync();
		PhysicsServer3D::get_singleton()->flush_queries();
		PhysicsServer3D::get_singleton()->end_sync();
	}
#endif
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::get_singleton()) {
		PhysicsServer2D::get_singleton()->sync();
		PhysicsServer2D::get_singleton()->flush_queries();
		PhysicsServer2D::get_singleton()->end_sync();
	}
#endif
	if (SceneTree::get_singleton()) {
		SceneTree::get_singleton()->flush_transform_notifications();
	}
	if (MessageQueue::get_singleton()) {
		MessageQueue::get_singleton()->flush();
	}
}

void SimCaptureService::_render_viewport_frames(int p_frames, double p_step) {
	if (!RenderingServer::get_singleton()) {
		return;
	}
	if (SceneTree::get_singleton()) {
		SceneTree::get_singleton()->flush_transform_notifications();
	}
	if (sim_viewport) {
		sim_viewport->update_canvas_items();
	}
	int count = MAX(1, p_frames);
	for (int i = 0; i < count; i++) {
		RenderingServer::get_singleton()->draw(false, p_step);
		RenderingServer::get_singleton()->sync();
	}
}

Ref<Image> SimCaptureService::_readback_viewport_image() {
	if (!sim_viewport) {
		return Ref<Image>();
	}
	Ref<ViewportTexture> vtex = sim_viewport->get_texture();
	if (vtex.is_null()) {
		return Ref<Image>();
	}
	return vtex->get_image();
}

// ---------------------------------------------------------------------------
// Live scene inspection helpers
// ---------------------------------------------------------------------------

Dictionary SimCaptureService::_node_to_tree_dict(Node *p_node, Node *p_root, int p_depth, int p_max_depth, const Vector<String> &p_props) {
	Dictionary d;
	if (!p_node) {
		return d;
	}
	d["name"] = String(p_node->get_name());
	d["path"] = _relative_sim_path(p_node, p_root);
	d["class"] = p_node->get_class();

	if (const Node3D *n3 = Object::cast_to<Node3D>(p_node)) {
		d["visible"] = n3->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(n3->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(n3->get_global_position());
		d["rotation_degrees"] = ProtocolSchema::to_json_compatible(n3->get_rotation_degrees());
		d["scale"] = ProtocolSchema::to_json_compatible(n3->get_scale());
	} else if (const Node2D *n2 = Object::cast_to<Node2D>(p_node)) {
		d["visible"] = n2->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(n2->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(n2->get_global_position());
		d["rotation_degrees"] = n2->get_rotation_degrees();
		d["scale"] = ProtocolSchema::to_json_compatible(n2->get_scale());
	} else if (const Control *ctrl = Object::cast_to<Control>(p_node)) {
		d["visible"] = ctrl->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(ctrl->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(ctrl->get_global_position());
		d["size"] = ProtocolSchema::to_json_compatible(ctrl->get_size());
	}

	Ref<Script> scr = p_node->get_script();
	if (scr.is_valid()) {
		d["script"] = scr->get_path();
	}

	List<Node::GroupInfo> groups;
	p_node->get_groups(&groups);
	if (!groups.is_empty()) {
		Array ga;
		for (const Node::GroupInfo &gi : groups) {
			ga.push_back(String(gi.name));
		}
		d["groups"] = ga;
	}

	if (!p_props.is_empty()) {
		Dictionary props;
		for (int i = 0; i < p_props.size(); i++) {
			bool valid = false;
			Variant val = p_node->get(p_props[i], &valid);
			if (valid) {
				props[p_props[i]] = ProtocolSchema::to_json_compatible(val);
			}
		}
		if (!props.is_empty()) {
			d["properties"] = props;
		}
	}

	Array children;
	if (p_depth < p_max_depth) {
		for (int i = 0; i < p_node->get_child_count(); i++) {
			children.push_back(_node_to_tree_dict(p_node->get_child(i), p_root, p_depth + 1, p_max_depth, p_props));
		}
	}
	d["children"] = children;
	return d;
}

Dictionary SimCaptureService::_node_to_detail_dict(Node *p_node, Node *p_root, const Vector<String> &p_props) {
	Dictionary d;
	if (!p_node) {
		return d;
	}
	d["name"] = String(p_node->get_name());
	d["path"] = _relative_sim_path(p_node, p_root);
	d["class"] = p_node->get_class();
	d["object_id"] = (int64_t)p_node->get_instance_id();

	if (const Node3D *n3 = Object::cast_to<Node3D>(p_node)) {
		d["visible"] = n3->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(n3->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(n3->get_global_position());
		d["rotation_degrees"] = ProtocolSchema::to_json_compatible(n3->get_rotation_degrees());
		d["scale"] = ProtocolSchema::to_json_compatible(n3->get_scale());
		d["global_transform"] = ProtocolSchema::to_json_compatible(n3->get_global_transform());
	} else if (const Node2D *n2 = Object::cast_to<Node2D>(p_node)) {
		d["visible"] = n2->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(n2->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(n2->get_global_position());
		d["rotation_degrees"] = n2->get_rotation_degrees();
		d["scale"] = ProtocolSchema::to_json_compatible(n2->get_scale());
		d["global_transform"] = ProtocolSchema::to_json_compatible(n2->get_global_transform());
	} else if (const Control *ctrl = Object::cast_to<Control>(p_node)) {
		d["visible"] = ctrl->is_visible_in_tree();
		d["position"] = ProtocolSchema::to_json_compatible(ctrl->get_position());
		d["global_position"] = ProtocolSchema::to_json_compatible(ctrl->get_global_position());
		d["size"] = ProtocolSchema::to_json_compatible(ctrl->get_size());
	}

	// Common physics velocity properties if present on RigidBody/CharacterBody.
	static const char *VELOCITY_PROPS[] = { "velocity", "linear_velocity", "angular_velocity" };
	for (const char *vp_name : VELOCITY_PROPS) {
		bool valid = false;
		Variant v = p_node->get(vp_name, &valid);
		if (valid) {
			d[vp_name] = ProtocolSchema::to_json_compatible(v);
		}
	}

	// Script path and script-defined variables.
	Ref<Script> scr = p_node->get_script();
	if (scr.is_valid()) {
		d["script"] = scr->get_path();
		Dictionary script_vars;
		List<PropertyInfo> plist;
		if (p_node->get_script_instance()) {
			p_node->get_script_instance()->get_property_list(&plist);
			for (const PropertyInfo &pi : plist) {
				if (pi.usage & PROPERTY_USAGE_SCRIPT_VARIABLE) {
					Variant val;
					if (p_node->get_script_instance()->get(pi.name, val)) {
						script_vars[pi.name] = ProtocolSchema::to_json_compatible(val);
					}
				}
			}
		}
		d["script_variables"] = script_vars;
	}

	Dictionary props;
	if (!p_props.is_empty()) {
		for (int i = 0; i < p_props.size(); i++) {
			bool valid = false;
			Variant val = p_node->get(p_props[i], &valid);
			if (valid) {
				props[p_props[i]] = ProtocolSchema::to_json_compatible(val);
			}
		}
	}
	d["properties"] = props;
	return d;
}

// ---------------------------------------------------------------------------
// Command specifications
// ---------------------------------------------------------------------------

Vector<AuthoringCommandSpec> SimCaptureService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	{
		AuthoringCommandSpec s;
		s.cmd = "sim.start";
		s.summary = "Load and instantiate a scene inside an isolated offscreen SubViewport with own World3D and run _ready().";
		Dictionary props;
		props["scene_path"] = string_prop("Scene resource path (res://... or absolute path).");
		props["viewport_size"] = array_prop(integer_prop(), "Offscreen SubViewport size [width, height] (default [640, 360]).");
		props["seed"] = integer_prop("Optional deterministic RNG seed passed to Math::seed().");
		props["transparent_bg"] = boolean_prop("Enable transparent SubViewport background (default false).");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.step";
		s.summary = "Advance the live simulation by deterministic unlocked physics/process ticks with optional scheduled inputs.";
		Dictionary props;
		props["ticks"] = integer_prop("Number of fixed ticks to execute (default 1).");
		props["fixed_dt"] = number_prop("Fixed timestep in seconds per tick (default 1/60).");
		props["inputs"] = array_prop(object(), "Scheduled input events [{tick, type, action?, keycode?, pressed?, position?, relative?, button?, strength?}].");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.step_and_capture";
		s.summary = "Optionally start/restart a scene, step unlocked physics ticks, and capture offscreen GPU rgb/depth/normal/node_id_mask PNGs.";
		Dictionary props;
		props["scene_path"] = string_prop("Optional scene path to start if not started (or when restart=true).");
		props["restart"] = boolean_prop("Force restarting scene_path even if already running (default false).");
		props["viewport_size"] = array_prop(integer_prop(), "Offscreen SubViewport size [width, height] (default [640, 360]).");
		props["seed"] = integer_prop("Optional deterministic RNG seed.");
		props["transparent_bg"] = boolean_prop("Enable transparent SubViewport background (default false).");
		props["ticks"] = integer_prop("Number of fixed ticks to run before capturing (default 0).");
		props["fixed_dt"] = number_prop("Fixed timestep per tick (default 1/60).");
		props["inputs"] = array_prop(object(), "Scheduled inputs to inject during ticks.");
		props["captures"] = array_prop(string_prop("Capture buffer: 'rgb', 'depth', 'normal', or 'node_id_mask'."), "Buffers to capture (default ['rgb']).");
		props["output_dir"] = string_prop("Output directory (absolute or res:// path).");
		props["prefix"] = string_prop("Filename prefix for captured PNGs (default 'frame').");
		props["camera_path"] = string_prop("Optional Camera3D node path inside the simulated scene to activate for capture.");
		props["camera_transform"] = any_prop("Optional temporary Transform3D or {position, look_at?, rotation_degrees?} override for active Camera3D.");
		props["depth_near"] = number_prop("Optional near plane override for linearized depth pass.");
		props["depth_far"] = number_prop("Optional far plane override for linearized depth pass.");
		s.args_schema = object(props);
		s.result_schema = object();
		s.requires_gpu = true;
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.stop";
		s.summary = "Stop the running simulation and free its offscreen SubViewport and scene nodes cleanly.";
		s.args_schema = object();
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.query_tree";
		s.summary = "Inspect the live simulated scene tree hierarchy with transforms, visibility, scripts, and properties.";
		Dictionary props;
		props["root_path"] = string_prop("Optional subtree root path (default '.').");
		props["max_depth"] = integer_prop("Maximum traversal depth (default 16).");
		props["properties"] = array_prop(string_prop(), "Optional property names to include per node.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.query_node";
		s.summary = "Read live transforms, velocity, script variables, and selected properties of a simulated node.";
		Dictionary props;
		props["node_path"] = string_prop("Relative path to node inside simulated scene (default '.').");
		props["properties"] = array_prop(string_prop(), "Additional properties to read.");
		s.args_schema = object(props, req("node_path"));
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.query_physics";
		s.summary = "Execute a live 2D or 3D raycast or point query against the simulated viewport's physics space.";
		Dictionary props;
		props["space"] = string_prop("Physics space: '3d' or '2d' (default '3d').");
		props["query_type"] = string_prop("Query type: 'ray' or 'point' (default 'ray').");
		props["from"] = array_prop(number_prop(), "Ray start point [x,y,z] or [x,y].");
		props["to"] = array_prop(number_prop(), "Ray end point [x,y,z] or [x,y].");
		props["position"] = array_prop(number_prop(), "Point query position [x,y,z] or [x,y].");
		props["collision_mask"] = integer_prop("Collision bitmask (default 0xFFFFFFFF).");
		props["collide_with_bodies"] = boolean_prop("Collide with physics bodies (default true).");
		props["collide_with_areas"] = boolean_prop("Collide with areas (default false).");
		props["hit_from_inside"] = boolean_prop("Allow raycast hits starting inside shapes (default false).");
		props["max_results"] = integer_prop("Max results for point queries (default 32).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}
	{
		AuthoringCommandSpec s;
		s.cmd = "sim.eval";
		s.summary = "Evaluate a GDScript Expression or call a method on a live simulated node.";
		Dictionary props;
		props["node_path"] = string_prop("Target node path (default '.').");
		props["expression"] = string_prop("Godot Expression string evaluated with target node as base.");
		props["method"] = string_prop("Method name to invoke directly on target node.");
		props["args"] = array_prop(any_prop(), "Arguments array when invoking method.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

// ---------------------------------------------------------------------------
// Command execution
// ---------------------------------------------------------------------------

AuthoringOpResult SimCaptureService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (DebuggerService::get_singleton()) {
		DebuggerService::get_singleton()->ensure_in_process_hooks();
	}

	if (p_cmd == "sim.start") {
		return _cmd_start(p_args, p_ctx);
	}
	if (p_cmd == "sim.step") {
		return _cmd_step(p_args, p_ctx);
	}
	if (p_cmd == "sim.step_and_capture") {
		return _cmd_step_and_capture(p_args, p_ctx);
	}
	if (p_cmd == "sim.stop") {
		return _cmd_stop(p_args, p_ctx);
	}
	if (p_cmd == "sim.query_tree") {
		return _cmd_query_tree(p_args, p_ctx);
	}
	if (p_cmd == "sim.query_node") {
		return _cmd_query_node(p_args, p_ctx);
	}
	if (p_cmd == "sim.query_physics") {
		return _cmd_query_physics(p_args, p_ctx);
	}
	if (p_cmd == "sim.eval") {
		return _cmd_eval(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, "SimCaptureService does not handle command '" + p_cmd + "'.");
}

AuthoringOpResult SimCaptureService::_cmd_start(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", String());
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "scene_path", "scene_path is required.");
	}

	String res_path = scene_path;
	if (!res_path.begins_with("res://") && !res_path.begins_with("uid://")) {
		if (p_ctx.session) {
			res_path = p_ctx.session->to_res_path(scene_path);
		} else if (ProjectSettings::get_singleton()) {
			res_path = ProjectSettings::get_singleton()->localize_path(scene_path);
		}
	}

	SceneTree *tree = SceneTree::get_singleton();
	if (!tree || !tree->get_root()) {
		return AuthoringOpResult::failure("ENGINE_ERROR", "sim.start", "SceneTree singleton or root Window is not initialized.");
	}

	_stop_sim();

	Size2i vp_size(640, 360);
	if (p_args.has("viewport_size") && p_args["viewport_size"].get_type() == Variant::ARRAY) {
		Array sz = p_args["viewport_size"];
		if (sz.size() >= 2) {
			vp_size.x = CLAMP((int)sz[0], 16, 4096);
			vp_size.y = CLAMP((int)sz[1], 16, 4096);
		}
	}
	bool transp = bool(p_args.get("transparent_bg", false));

	if (p_args.has("seed")) {
		uint64_t seed_val = (uint64_t)(int64_t)p_args["seed"];
		Math::seed(seed_val);
	}

	uint64_t seq_before = DebuggerService::get_singleton() ? DebuggerService::get_singleton()->get_current_diagnostic_seq() : 0;

	Error load_err = OK;
	Ref<Resource> res = ResourceLoader::load(res_path, "", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP, &load_err);
	Ref<PackedScene> packed = res;
	if (packed.is_null()) {
		return AuthoringOpResult::failure("SCENE_LOAD_FAILED", res_path, vformat("Failed to load PackedScene '%s' (err=%d).", res_path, (int)load_err));
	}

	Node *instance = packed->instantiate(PackedScene::GEN_EDIT_STATE_DISABLED);
	if (!instance) {
		return AuthoringOpResult::failure("SCENE_INSTANTIATE_FAILED", res_path, "PackedScene::instantiate() returned null for '" + res_path + "'.");
	}

	SubViewport *vp = nullptr;
	if (sim_viewport && ObjectDB::get_instance(sim_viewport_id) == sim_viewport) {
		vp = sim_viewport;
		if (vp->get_parent() != tree->get_root()) {
			if (vp->get_parent()) {
				vp->get_parent()->remove_child(vp);
			}
			tree->get_root()->add_child(vp);
		}
		if (vp->get_size() != vp_size) {
			vp->set_size(vp_size);
			has_captured_once = false;
		}
		vp->set_update_mode(SubViewport::UPDATE_ALWAYS);
		vp->set_clear_mode(SubViewport::CLEAR_MODE_ALWAYS);
		vp->set_transparent_background(transp);
		vp->set_handle_input_locally(true);
	} else {
		vp = memnew(SubViewport);
		vp->set_name("AuthoringSimViewport");
		vp->set_size(vp_size);
		vp->set_use_own_world_3d(true);
		vp->set_update_mode(SubViewport::UPDATE_ALWAYS);
		vp->set_clear_mode(SubViewport::CLEAR_MODE_ALWAYS);
		vp->set_transparent_background(transp);
		vp->set_handle_input_locally(true);
		tree->get_root()->add_child(vp);
		has_captured_once = false;
	}
	vp->add_child(instance);
	_ensure_shaders();

#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::get_singleton()) {
		PhysicsServer3D::get_singleton()->set_active(true);
	}
#endif
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::get_singleton()) {
		PhysicsServer2D::get_singleton()->set_active(true);
	}
#endif
#ifndef NAVIGATION_3D_DISABLED
	if (NavigationServer3D::get_singleton()) {
		NavigationServer3D::get_singleton()->set_active(true);
	}
#endif
#ifndef NAVIGATION_2D_DISABLED
	if (NavigationServer2D::get_singleton()) {
		NavigationServer2D::get_singleton()->set_active(true);
	}
#endif

	if (MessageQueue::get_singleton()) {
		MessageQueue::get_singleton()->flush();
	}

	sim_viewport = vp;
	sim_viewport_id = vp->get_instance_id();
	sim_root = instance;
	sim_root_id = instance->get_instance_id();
	current_scene_path = res_path;
	viewport_size = vp_size;
	transparent_bg = transp;
	total_ticks = 0;
	sim_time = 0.0;

	Dictionary res_dict;
	res_dict["running"] = true;
	res_dict["scene_path"] = current_scene_path;
	res_dict["root_name"] = String(sim_root->get_name());
	res_dict["root_class"] = sim_root->get_class();
	Array sz_arr;
	sz_arr.push_back(viewport_size.x);
	sz_arr.push_back(viewport_size.y);
	res_dict["viewport_size"] = sz_arr;
	res_dict["has_camera_3d"] = (sim_viewport->get_camera_3d() != nullptr);
	res_dict["has_camera_2d"] = (sim_viewport->get_camera_2d() != nullptr);

	AuthoringOpResult op = AuthoringOpResult::success(res_dict);
	Array diag_arr;
	int err_count = 0;
	if (DebuggerService::get_singleton()) {
		Vector<DebuggerService::CapturedDiagnostic> diags = DebuggerService::get_singleton()->get_diagnostics_since(seq_before, true, "in_process");
		for (int i = 0; i < diags.size(); i++) {
			diag_arr.push_back(diags[i].to_dict());
			if (diags[i].severity != "warning") {
				err_count++;
				op.diagnostics.push_back(diags[i].to_authoring_diagnostic(p_ctx.current_op_index));
			}
		}
	}
	res_dict["error_count"] = err_count;
	res_dict["diagnostics"] = diag_arr;
	op.result = res_dict;
	return op;
}

AuthoringOpResult SimCaptureService::_cmd_step(const Dictionary &p_args, AuthoringContext &p_ctx) {
	uint64_t step_total_t0 = OS::get_singleton() ? OS::get_singleton()->get_ticks_usec() : 0;
	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.step", "No simulation is running. Call sim.start first.");
	}
	SceneTree *tree = SceneTree::get_singleton();
	if (!tree) {
		return AuthoringOpResult::failure("ENGINE_ERROR", "sim.step", "SceneTree singleton is not initialized.");
	}

	int ticks = CLAMP((int)p_args.get("ticks", 1), 0, 100000);
	double fixed_dt = double(p_args.get("fixed_dt", 1.0 / 60.0));
	if (fixed_dt <= 0.0) {
		fixed_dt = 1.0 / 60.0;
	}

	// Group scheduled inputs by tick index for O(1) lookup per tick.
	HashMap<int, Vector<Dictionary>> scheduled_inputs;
	if (p_args.has("inputs") && p_args["inputs"].get_type() == Variant::ARRAY) {
		Array inputs = p_args["inputs"];
		for (int i = 0; i < inputs.size(); i++) {
			if (inputs[i].get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary inp = inputs[i];
			int t = (int)inp.get("tick", 0);
			scheduled_inputs[t].push_back(inp);
		}
	}

#ifndef PHYSICS_3D_DISABLED
	if (PhysicsServer3D::get_singleton()) {
		PhysicsServer3D::get_singleton()->set_active(true);
	}
#endif
#ifndef PHYSICS_2D_DISABLED
	if (PhysicsServer2D::get_singleton()) {
		PhysicsServer2D::get_singleton()->set_active(true);
	}
#endif

	uint64_t seq_before = DebuggerService::get_singleton() ? DebuggerService::get_singleton()->get_current_diagnostic_seq() : 0;
	uint64_t t0_usec = OS::get_singleton() ? OS::get_singleton()->get_ticks_usec() : 0;

	// If ticks == 0 but inputs were given for tick 0, still inject them.
	if (ticks == 0 && scheduled_inputs.has(0)) {
		const Vector<Dictionary> &evs = scheduled_inputs[0];
		for (int e = 0; e < evs.size(); e++) {
			_inject_input_event(evs[e]);
		}
		if (Input::get_singleton()) {
			Input::get_singleton()->flush_buffered_events();
		}
	}

	for (int tick = 0; tick < ticks; tick++) {
		// 1. Inject scheduled inputs for this tick.
		if (scheduled_inputs.has(tick)) {
			const Vector<Dictionary> &evs = scheduled_inputs[tick];
			for (int e = 0; e < evs.size(); e++) {
				_inject_input_event(evs[e]);
			}
		}
		if (Input::get_singleton()) {
			Input::get_singleton()->flush_buffered_events();
		}

		// 2. Unlocked deterministic tick step matching Main::iteration() server order (zero wall-clock sleep).
		tree->iteration_prepare();

#ifndef PHYSICS_3D_DISABLED
		if (PhysicsServer3D::get_singleton()) {
			PhysicsServer3D::get_singleton()->sync();
			PhysicsServer3D::get_singleton()->flush_queries();
		}
#endif
#ifndef PHYSICS_2D_DISABLED
		if (PhysicsServer2D::get_singleton()) {
			PhysicsServer2D::get_singleton()->sync();
			PhysicsServer2D::get_singleton()->flush_queries();
		}
#endif

		tree->physics_process(fixed_dt);

#ifndef NAVIGATION_2D_DISABLED
		if (NavigationServer2D::get_singleton()) {
			NavigationServer2D::get_singleton()->physics_process(fixed_dt);
		}
#endif
#ifndef NAVIGATION_3D_DISABLED
		if (NavigationServer3D::get_singleton()) {
			NavigationServer3D::get_singleton()->physics_process(fixed_dt);
		}
#endif

		if (MessageQueue::get_singleton()) {
			MessageQueue::get_singleton()->flush();
		}

#ifndef PHYSICS_3D_DISABLED
		if (PhysicsServer3D::get_singleton()) {
			PhysicsServer3D::get_singleton()->end_sync();
			PhysicsServer3D::get_singleton()->step((real_t)fixed_dt);
		}
#endif
#ifndef PHYSICS_2D_DISABLED
		if (PhysicsServer2D::get_singleton()) {
			PhysicsServer2D::get_singleton()->end_sync();
			PhysicsServer2D::get_singleton()->step((real_t)fixed_dt);
		}
#endif

		if (MessageQueue::get_singleton()) {
			MessageQueue::get_singleton()->flush();
		}

		tree->iteration_end();
		tree->process(fixed_dt);

		if (MessageQueue::get_singleton()) {
			MessageQueue::get_singleton()->flush();
		}

#ifndef NAVIGATION_2D_DISABLED
		if (NavigationServer2D::get_singleton()) {
			NavigationServer2D::get_singleton()->process(fixed_dt);
		}
#endif
#ifndef NAVIGATION_3D_DISABLED
		if (NavigationServer3D::get_singleton()) {
			NavigationServer3D::get_singleton()->process(fixed_dt);
		}
#endif

		total_ticks++;
		sim_time += fixed_dt;
	}

	// Ensure final physics step's updated transforms are synced back to scene nodes immediately.
	if (ticks > 0) {
		_sync_physics_transforms();
	}

	uint64_t elapsed_usec = OS::get_singleton() ? (OS::get_singleton()->get_ticks_usec() - t0_usec) : 0;

	Dictionary res_dict;
	res_dict["ticks_executed"] = ticks;
	res_dict["total_ticks"] = total_ticks;
	res_dict["sim_time"] = sim_time;
	res_dict["fixed_dt"] = fixed_dt;
	res_dict["elapsed_ms"] = double(elapsed_usec) / 1000.0;

	AuthoringOpResult op = AuthoringOpResult::success(res_dict);
	Array diag_arr;
	int err_count = 0;
	if (DebuggerService::get_singleton()) {
		Vector<DebuggerService::CapturedDiagnostic> diags = DebuggerService::get_singleton()->get_diagnostics_since(seq_before, true, "in_process");
		for (int i = 0; i < diags.size(); i++) {
			diag_arr.push_back(diags[i].to_dict());
			if (diags[i].severity != "warning") {
				err_count++;
				op.diagnostics.push_back(diags[i].to_authoring_diagnostic(p_ctx.current_op_index));
			}
		}
	}
	uint64_t total_usec = OS::get_singleton() ? (OS::get_singleton()->get_ticks_usec() - step_total_t0) : elapsed_usec;
	double usec_per_tick = (ticks > 0) ? (double(elapsed_usec) / double(ticks)) : 0.0;

	last_step_ticks = ticks;
	last_step_physics_usec = elapsed_usec;
	last_usec_per_tick = usec_per_tick;

	Dictionary timing_usec;
	timing_usec["physics_usec"] = (int64_t)elapsed_usec;
	timing_usec["total_usec"] = (int64_t)total_usec;
	timing_usec["usec_per_tick"] = usec_per_tick;
	res_dict["timing_usec"] = timing_usec;

	{
		Dictionary trace_args;
		trace_args["ticks"] = ticks;
		trace_args["fixed_dt"] = fixed_dt;
		trace_args["scene_path"] = current_scene_path;
		_record_trace_span("sim.step", "sim.physics", t0_usec, elapsed_usec, trace_args, 0);
	}

	res_dict["error_count"] = err_count;
	res_dict["diagnostics"] = diag_arr;
	op.result = res_dict;
	return op;
}

AuthoringOpResult SimCaptureService::_cmd_step_and_capture(const Dictionary &p_args, AuthoringContext &p_ctx) {
	uint64_t total_t0 = OS::get_singleton() ? OS::get_singleton()->get_ticks_usec() : 0;
	String scene_path = p_args.get("scene_path", String());
	bool restart = bool(p_args.get("restart", false));

	Vector<AuthoringDiagnostic> accumulated_diags;
	Array all_captured_diags;

	// 1. Start or restart simulation if requested.
	if (!scene_path.is_empty()) {
		String res_path = scene_path;
		if (!res_path.begins_with("res://") && !res_path.begins_with("uid://") && p_ctx.session) {
			res_path = p_ctx.session->to_res_path(scene_path);
		}
		if (!_has_live_sim() || restart || res_path != current_scene_path) {
			AuthoringOpResult start_res = _cmd_start(p_args, p_ctx);
			if (!start_res.ok) {
				return start_res;
			}
			accumulated_diags.append_array(start_res.diagnostics);
			if (start_res.result.get_type() == Variant::DICTIONARY) {
				Dictionary sd = start_res.result;
				if (sd.has("diagnostics") && sd["diagnostics"].get_type() == Variant::ARRAY) {
					Array arr = sd["diagnostics"];
					for (int i = 0; i < arr.size(); i++) {
						all_captured_diags.push_back(arr[i]);
					}
				}
			}
		}
	}

	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.step_and_capture", "No simulation is running and no scene_path was provided.");
	}

	// Update viewport size if explicitly requested on an already-running simulation.
	if (p_args.has("viewport_size") && p_args["viewport_size"].get_type() == Variant::ARRAY) {
		Array sz = p_args["viewport_size"];
		if (sz.size() >= 2) {
			Size2i req_sz(CLAMP((int)sz[0], 16, 4096), CLAMP((int)sz[1], 16, 4096));
			if (req_sz != viewport_size) {
				sim_viewport->set_size(req_sz);
				viewport_size = req_sz;
				has_captured_once = false;
			}
		}
	}

	// 2. Run ticks if ticks > 0 or inputs provided.
	int ticks = (int)p_args.get("ticks", 0);
	double fixed_dt = double(p_args.get("fixed_dt", 1.0 / 60.0));
	if (fixed_dt <= 0.0) {
		fixed_dt = 1.0 / 60.0;
	}
	bool has_inputs = p_args.has("inputs") && p_args["inputs"].get_type() == Variant::ARRAY && Array(p_args["inputs"]).size() > 0;
	double step_elapsed_ms = 0.0;
	uint64_t physics_usec = 0;

	if (ticks > 0 || has_inputs) {
		AuthoringOpResult step_res = _cmd_step(p_args, p_ctx);
		if (!step_res.ok) {
			return step_res;
		}
		accumulated_diags.append_array(step_res.diagnostics);
		if (step_res.result.get_type() == Variant::DICTIONARY) {
			Dictionary sd = step_res.result;
			step_elapsed_ms = double(sd.get("elapsed_ms", 0.0));
			if (sd.has("timing_usec") && sd["timing_usec"].get_type() == Variant::DICTIONARY) {
				Dictionary td = sd["timing_usec"];
				physics_usec = (uint64_t)MAX((int64_t)0, (int64_t)td.get("physics_usec", (int64_t)0));
			}
			if (sd.has("diagnostics") && sd["diagnostics"].get_type() == Variant::ARRAY) {
				Array arr = sd["diagnostics"];
				for (int i = 0; i < arr.size(); i++) {
					all_captured_diags.push_back(arr[i]);
				}
			}
		}
	}

	// 3. Resolve output directory and prefix.
	String out_dir = p_args.get("output_dir", String());
	if (out_dir.is_empty()) {
		String root_dir = !p_ctx.project_root.is_empty() ? p_ctx.project_root : (p_ctx.session ? p_ctx.session->get_project_root() : String());
		if (root_dir.is_empty() && ProjectSettings::get_singleton()) {
			root_dir = ProjectSettings::get_singleton()->globalize_path("res://");
		}
		out_dir = root_dir.path_join(".godot/sim_captures");
	} else if (out_dir.begins_with("res://") || out_dir.begins_with("user://")) {
		if (p_ctx.session && out_dir.begins_with("res://")) {
			out_dir = p_ctx.session->resolve_path(out_dir);
		} else if (ProjectSettings::get_singleton()) {
			out_dir = ProjectSettings::get_singleton()->globalize_path(out_dir);
		}
	}
	out_dir = out_dir.simplify_path();
	DirAccess::make_dir_recursive_absolute(out_dir);

	String prefix = p_args.get("prefix", String("frame"));
	if (prefix.is_empty()) {
		prefix = "frame";
	}

	// 4. Optional temporary camera selection / transform override.
	Camera3D *prev_cam = sim_viewport->get_camera_3d();
	Camera3D *override_cam = nullptr;
	bool cam_xf_overridden = false;
	Transform3D saved_cam_xf;

	if (p_args.has("camera_path")) {
		String cam_path = p_args["camera_path"];
		if (!cam_path.is_empty()) {
			Node *cn = _resolve_sim_node(cam_path);
			override_cam = Object::cast_to<Camera3D>(cn);
			if (!override_cam) {
				return AuthoringOpResult::failure("NODE_NOT_FOUND", cam_path, "camera_path did not resolve to a Camera3D node.");
			}
			override_cam->make_current();
		}
	}

	Camera3D *active_cam = sim_viewport->get_camera_3d();
	if (active_cam && p_args.has("camera_transform")) {
		Transform3D new_xf;
		if (_parse_transform3d(p_args["camera_transform"], new_xf)) {
			saved_cam_xf = active_cam->get_global_transform();
			active_cam->set_global_transform(new_xf);
			cam_xf_overridden = true;
		}
	}

	// 5. Parse requested capture buffer kinds.
	Vector<String> capture_kinds;
	if (p_args.has("captures") && p_args["captures"].get_type() == Variant::ARRAY) {
		Array caps = p_args["captures"];
		for (int i = 0; i < caps.size(); i++) {
			String k = String(caps[i]).to_lower().strip_edges();
			if (!k.is_empty()) {
				capture_kinds.push_back(k);
			}
		}
	}
	if (capture_kinds.is_empty()) {
		capture_kinds.push_back("rgb");
	}

	// 6. Execute capture passes:
	//    Phase A: RGB GPU render + readback (uses original scene materials & environment).
	//    Phase B: ONE shared AuxiliaryPassGuard + ONE renderable walk across depth/normal/node_id_mask
	//             (2 frames on first aux pass to settle linear tonemap/BG_COLOR/disabled AA, 1 frame per subsequent aux pass).
	//    Phase C: Parallel fast lossless PNG encode (PNG_IMAGE_FLAG_FAST) + direct scanline stats via WorkerThreadPool.
	OS *os = OS::get_singleton();
	uint64_t capture_passes_t0 = os ? os->get_ticks_usec() : 0;

	Vector<CaptureJob> jobs;
	Vector<int> rgb_job_indices;
	Vector<int> aux_job_indices;
	bool need_node_id_mask = false;
	String cap_err;
	bool cap_ok = true;

	for (int i = 0; i < capture_kinds.size(); i++) {
		const String &kind = capture_kinds[i];
		if (kind != "rgb" && kind != "depth" && kind != "normal" && kind != "node_id_mask") {
			cap_ok = false;
			cap_err = "Unsupported capture kind '" + kind + "'. Expected one of: rgb, depth, normal, node_id_mask.";
			break;
		}
		CaptureJob job;
		job.kind = kind;
		job.out_path = out_dir.path_join(prefix + "_" + kind + ".png");
		jobs.push_back(job);
		int idx = jobs.size() - 1;
		if (kind == "rgb") {
			rgb_job_indices.push_back(idx);
		} else {
			aux_job_indices.push_back(idx);
			if (kind == "node_id_mask") {
				need_node_id_mask = true;
			}
		}
	}

	Dictionary gpu_timestamps;
	int rd_ts_budget = 0;
	bool rd_ts_enabled = _rd_can_capture_timestamps(rd_ts_budget);
	int rd_ts_emitted = 0;

	// Phase A: RGB GPU render + readback.
	if (cap_ok && !rgb_job_indices.is_empty()) {
		for (int ri = 0; ri < rgb_job_indices.size(); ri++) {
			CaptureJob &job = jobs.write[rgb_job_indices[ri]];
			job.gpu_t0_usec = os ? os->get_ticks_usec() : 0;
			if (rd_ts_enabled) {
				_rd_emit_timestamp("sim_capture_rgb_begin", rd_ts_emitted, rd_ts_budget);
			}
			int frames = has_captured_once ? 1 : 2;
			_render_viewport_frames(frames, fixed_dt);
			has_captured_once = true;
			job.image = _readback_viewport_image();
			if (rd_ts_enabled) {
				_rd_emit_timestamp("sim_capture_rgb_end", rd_ts_emitted, rd_ts_budget);
				_harvest_rd_timestamps(gpu_timestamps);
			}
			job.gpu_readback_usec = os ? (os->get_ticks_usec() - job.gpu_t0_usec) : 0;
			if (job.image.is_null() || job.image->is_empty()) {
				cap_ok = false;
				cap_err = "SubViewport texture readback returned empty image (verify --rendering-driver vulkan or d3d12 is active).";
				break;
			}
		}
	}

	// Phase B: Shared AuxiliaryPassGuard for depth / normal / node_id_mask.
	if (cap_ok && !aux_job_indices.is_empty()) {
		_ensure_shaders();

		Camera3D *cam = sim_viewport ? sim_viewport->get_camera_3d() : nullptr;
		float near_plane = cam ? (float)cam->get_near() : 0.05f;
		float far_plane = cam ? (float)cam->get_far() : 100.0f;
		if (p_args.has("depth_near")) {
			near_plane = MAX(0.001f, (float)double(p_args["depth_near"]));
		}
		if (p_args.has("depth_far")) {
			far_plane = MAX(near_plane + 0.01f, (float)double(p_args["depth_far"]));
		}

		{
			AuxiliaryPassGuard guard(sim_viewport);
			Vector<GeometryInstance3D *> geoms;
			Vector<CanvasItem *> canvas_items;
			_collect_visible_renderables_recursive(sim_root, geoms, canvas_items);

			for (int g_idx = 0; g_idx < geoms.size(); g_idx++) {
				guard.save_geom(geoms[g_idx]);
			}
			if (need_node_id_mask) {
				for (int c_idx = 0; c_idx < canvas_items.size(); c_idx++) {
					guard.save_canvas_item(canvas_items[c_idx]);
				}
				while (node_id_3d_pool.size() < geoms.size()) {
					Ref<ShaderMaterial> mat;
					mat.instantiate();
					mat->set_shader(node_id_3d_shader);
					node_id_3d_pool.push_back(mat);
				}
				while (node_id_2d_pool.size() < canvas_items.size()) {
					Ref<ShaderMaterial> mat;
					mat.instantiate();
					mat->set_shader(node_id_2d_shader);
					node_id_2d_pool.push_back(mat);
				}
			}

			bool aux_env_applied = false;
			for (int ai = 0; ai < aux_job_indices.size(); ai++) {
				CaptureJob &job = jobs.write[aux_job_indices[ai]];
				job.gpu_t0_usec = os ? os->get_ticks_usec() : 0;
				job.has_3d_camera = (cam != nullptr);
				const int aux_frames = aux_env_applied ? 1 : 2;

				if (job.kind == "depth") {
					job.depth_near = near_plane;
					job.depth_far = far_plane;
					depth_material->set_shader_parameter("near_plane", near_plane);
					depth_material->set_shader_parameter("far_plane", far_plane);

					// Background white = 1.0 (far plane) matches clamp((-VERTEX.z - near)/(far - near), 0, 1).
					const Color bg_white(1.0f, 1.0f, 1.0f, 1.0f);
					if (!aux_env_applied) {
						guard.apply_clean_environment(bg_white, true, cached_flat_env);
						aux_env_applied = true;
					} else {
						guard.switch_environment_bg(bg_white, true, cached_flat_env);
					}

					for (int g_idx = 0; g_idx < geoms.size(); g_idx++) {
						geoms[g_idx]->set_material_override(depth_material);
						geoms[g_idx]->set_material_overlay(Ref<Material>());
					}
				} else if (job.kind == "normal") {
					const Color bg_black(0.0f, 0.0f, 0.0f, 1.0f);
					if (!aux_env_applied) {
						guard.apply_clean_environment(bg_black, true, cached_flat_env);
						aux_env_applied = true;
					} else {
						guard.switch_environment_bg(bg_black, true, cached_flat_env);
					}

					for (int g_idx = 0; g_idx < geoms.size(); g_idx++) {
						geoms[g_idx]->set_material_override(normal_material);
						geoms[g_idx]->set_material_overlay(Ref<Material>());
					}
				} else if (job.kind == "node_id_mask") {
					// Solid black #000000 background, linear tonemapper, zero AA/MSAA/TAA/debanding/HDR2D.
					const Color bg_black(0.0f, 0.0f, 0.0f, 1.0f);
					if (!aux_env_applied) {
						guard.apply_clean_environment(bg_black, false, cached_flat_env);
						aux_env_applied = true;
					} else {
						guard.switch_environment_bg(bg_black, false, cached_flat_env);
					}

					uint32_t next_id = 1;
					job.mask_entries.clear();
					for (int g_idx = 0; g_idx < geoms.size(); g_idx++) {
						GeometryInstance3D *g = geoms[g_idx];
						uint32_t id = next_id++;
						uint8_t r = (uint8_t)((id >> 16) & 0xFF);
						uint8_t gr = (uint8_t)((id >> 8) & 0xFF);
						uint8_t b = (uint8_t)(id & 0xFF);

						MaskEntry entry;
						entry.id = id;
						entry.r = r;
						entry.g = gr;
						entry.b = b;
						entry.path = _relative_sim_path(g, sim_root);
						entry.class_name = g->get_class();
						entry.domain = "3d";
						job.mask_entries.push_back(entry);

						Ref<ShaderMaterial> mat = node_id_3d_pool[g_idx];
						mat->set_shader_parameter("id_srgb", Vector3(float(r) / 255.0f, float(gr) / 255.0f, float(b) / 255.0f));
						g->set_material_override(mat);
						g->set_material_overlay(Ref<Material>());
					}

					for (int c_idx = 0; c_idx < canvas_items.size(); c_idx++) {
						CanvasItem *ci = canvas_items[c_idx];
						uint32_t id = next_id++;
						uint8_t r = (uint8_t)((id >> 16) & 0xFF);
						uint8_t gr = (uint8_t)((id >> 8) & 0xFF);
						uint8_t b = (uint8_t)(id & 0xFF);

						MaskEntry entry;
						entry.id = id;
						entry.r = r;
						entry.g = gr;
						entry.b = b;
						entry.path = _relative_sim_path(ci, sim_root);
						entry.class_name = ci->get_class();
						entry.domain = "2d";
						job.mask_entries.push_back(entry);

						Ref<ShaderMaterial> mat = node_id_2d_pool[c_idx];
						mat->set_shader_parameter("id_srgb", Vector3(float(r) / 255.0f, float(gr) / 255.0f, float(b) / 255.0f));
						ci->set_use_parent_material(false);
						ci->set_material(mat);
					}
				}

				if (rd_ts_enabled) {
					_rd_emit_timestamp("sim_capture_" + job.kind + "_begin", rd_ts_emitted, rd_ts_budget);
				}
				_render_viewport_frames(aux_frames, 0.0);
				has_captured_once = true;
				job.image = _readback_viewport_image();
				if (rd_ts_enabled) {
					_rd_emit_timestamp("sim_capture_" + job.kind + "_end", rd_ts_emitted, rd_ts_budget);
					_harvest_rd_timestamps(gpu_timestamps);
				}
				job.gpu_readback_usec = os ? (os->get_ticks_usec() - job.gpu_t0_usec) : 0;

				if (job.image.is_null() || job.image->is_empty()) {
					cap_ok = false;
					cap_err = job.kind + " pass readback returned empty image.";
					break;
				}
			}
			// Guard destructor restores EVERY material, environment, and viewport AA setting here once.
		}
	}

	// Restore camera overrides cleanly before parallel CPU encoding.
	if (cam_xf_overridden && active_cam) {
		active_cam->set_global_transform(saved_cam_xf);
	}
	if (override_cam && prev_cam && prev_cam != override_cam) {
		prev_cam->make_current();
	}

	if (!cap_ok) {
		return AuthoringOpResult::failure("CAPTURE_FAILED", "sim.step_and_capture", cap_err);
	}

	// Phase C: Parallel fast lossless PNG encode + scanline stats via WorkerThreadPool.
	uint64_t parallel_encode_t0 = os ? os->get_ticks_usec() : 0;
	CaptureJob *jobs_ptr = jobs.ptrw();
	if (jobs.size() > 1 && WorkerThreadPool::get_singleton()) {
		WorkerThreadPool::GroupID gid = WorkerThreadPool::get_singleton()->add_native_group_task(
				&_process_capture_job_worker,
				jobs_ptr,
				jobs.size(),
				jobs.size(),
				true,
				"SimCaptureParallelEncode");
		WorkerThreadPool::get_singleton()->wait_for_group_task_completion(gid);
	} else {
		for (int i = 0; i < jobs.size(); i++) {
			_process_capture_job_worker(jobs_ptr, (uint32_t)i);
		}
	}
	uint64_t parallel_encode_wall_usec = os ? (os->get_ticks_usec() - parallel_encode_t0) : 0;

	// Assemble capture dictionaries, legends, artifacts, sub-pass timings, and Chrome Trace spans.
	Dictionary captures_dict;
	Dictionary legend_dict;
	Dictionary pass_usec_dict;
	Vector<AuthoringArtifact> artifacts;

	uint64_t rgb_usec = 0, rgb_gpu_readback_usec = 0, rgb_encode_usec = 0, rgb_stats_usec = 0;
	uint64_t depth_usec = 0, depth_gpu_readback_usec = 0, depth_encode_usec = 0, depth_stats_usec = 0;
	uint64_t normal_usec = 0, normal_gpu_readback_usec = 0, normal_encode_usec = 0, normal_stats_usec = 0;
	uint64_t node_id_mask_usec = 0, node_id_mask_gpu_readback_usec = 0, node_id_mask_encode_usec = 0, node_id_mask_stats_usec = 0;

	for (int i = 0; i < jobs.size(); i++) {
		const CaptureJob &job = jobs[i];
		if (!job.ok) {
			return AuthoringOpResult::failure("CAPTURE_FAILED", "sim.step_and_capture", job.error_msg);
		}

		Dictionary info;
		info["path"] = job.out_path;
		info["width"] = job.width;
		info["height"] = job.height;

		if (job.kind == "rgb") {
			info["non_black_pixels"] = job.non_black_pixels;
			info["mean_luma"] = job.mean_luma;
		} else if (job.kind == "depth") {
			info["near"] = job.depth_near;
			info["far"] = job.depth_far;
			info["min_depth"] = job.min_depth;
			info["max_depth"] = job.max_depth;
			info["geometry_pixels"] = job.geometry_pixels;
			info["has_3d_camera"] = job.has_3d_camera;
			info["background"] = "white (1.0 = far)";
		} else if (job.kind == "normal") {
			info["space"] = "view_space";
			info["encoding"] = "NORMAL * 0.5 + 0.5";
			info["has_3d_camera"] = job.has_3d_camera;
			info["background"] = "black";
		} else if (job.kind == "node_id_mask") {
			int visible_node_count = 0;
			for (int e_idx = 0; e_idx < job.mask_entries.size(); e_idx++) {
				const MaskEntry &e = job.mask_entries[e_idx];
				Dictionary item;
				Array rgb;
				rgb.push_back((int)e.r);
				rgb.push_back((int)e.g);
				rgb.push_back((int)e.b);
				item["rgb"] = rgb;
				item["hex"] = vformat("#%02x%02x%02x", (int)e.r, (int)e.g, (int)e.b);
				item["path"] = e.path;
				item["class"] = e.class_name;
				item["domain"] = e.domain;
				item["pixel_count"] = e.pixel_count;
				Array bbox;
				if (e.pixel_count > 0) {
					visible_node_count++;
					bbox.push_back(e.min_x);
					bbox.push_back(e.min_y);
					bbox.push_back(e.max_x - e.min_x + 1);
					bbox.push_back(e.max_y - e.min_y + 1);
				} else {
					bbox.push_back(0);
					bbox.push_back(0);
					bbox.push_back(0);
					bbox.push_back(0);
				}
				item["bbox"] = bbox;
				legend_dict[itos(e.id)] = item;
			}
			info["assigned_nodes"] = job.mask_entries.size();
			info["visible_nodes"] = visible_node_count;
			info["background_pixels"] = job.background_pixels;
			info["unmatched_pixels"] = job.unmatched_pixels;
			info["legend"] = legend_dict;
		}

		uint64_t pass_total = job.gpu_readback_usec + job.encode_usec + job.stats_usec;
		if (job.kind == "rgb") {
			rgb_gpu_readback_usec += job.gpu_readback_usec;
			rgb_encode_usec += job.encode_usec;
			rgb_stats_usec += job.stats_usec;
			rgb_usec += pass_total;
		} else if (job.kind == "depth") {
			depth_gpu_readback_usec += job.gpu_readback_usec;
			depth_encode_usec += job.encode_usec;
			depth_stats_usec += job.stats_usec;
			depth_usec += pass_total;
		} else if (job.kind == "normal") {
			normal_gpu_readback_usec += job.gpu_readback_usec;
			normal_encode_usec += job.encode_usec;
			normal_stats_usec += job.stats_usec;
			normal_usec += pass_total;
		} else if (job.kind == "node_id_mask") {
			node_id_mask_gpu_readback_usec += job.gpu_readback_usec;
			node_id_mask_encode_usec += job.encode_usec;
			node_id_mask_stats_usec += job.stats_usec;
			node_id_mask_usec += pass_total;
		}
		pass_usec_dict[job.kind] = (int64_t)pass_total;

		// Emit Chrome Trace spans for GPU readback (tid=0) and parallel CPU encode/stats (tid=1+i).
		Dictionary pass_args;
		pass_args["kind"] = job.kind;
		pass_args["width"] = job.width;
		pass_args["height"] = job.height;
		_record_trace_span("sim.capture." + job.kind + ".gpu_readback", "sim.capture", job.gpu_t0_usec, job.gpu_readback_usec, pass_args, 0);
		_record_trace_span("sim.capture." + job.kind + ".encode", "sim.capture.encode", job.encode_t0_usec, job.encode_usec, pass_args, (int64_t)(1 + i));
		_record_trace_span("sim.capture." + job.kind + ".stats", "sim.capture.stats", job.stats_t0_usec, job.stats_usec, pass_args, (int64_t)(1 + i));

		captures_dict[job.kind] = info;
		AuthoringArtifact art;
		art.kind = job.kind;
		art.path = job.out_path;
		artifacts.push_back(art);
	}

	uint64_t capture_passes_usec = os ? (os->get_ticks_usec() - capture_passes_t0) : 0;
	uint64_t total_usec = os ? (os->get_ticks_usec() - total_t0) : 0;
	double usec_per_tick = (ticks > 0) ? (double(physics_usec) / double(ticks)) : 0.0;

	last_capture_total_usec = capture_passes_usec;
	last_pass_usec = pass_usec_dict;

	{
		Dictionary total_args;
		total_args["scene_path"] = current_scene_path;
		total_args["ticks"] = ticks;
		total_args["capture_count"] = jobs.size();
		_record_trace_span("sim.step_and_capture", "sim", total_t0, total_usec, total_args, 0);
	}

	Dictionary timing_usec;
	timing_usec["physics_usec"] = (int64_t)physics_usec;
	timing_usec["total_usec"] = (int64_t)total_usec;
	timing_usec["usec_per_tick"] = usec_per_tick;
	timing_usec["parallel_encode_wall_usec"] = (int64_t)parallel_encode_wall_usec;
	timing_usec["rgb_usec"] = (int64_t)rgb_usec;
	timing_usec["rgb_gpu_readback_usec"] = (int64_t)rgb_gpu_readback_usec;
	timing_usec["rgb_encode_usec"] = (int64_t)rgb_encode_usec;
	timing_usec["rgb_stats_usec"] = (int64_t)rgb_stats_usec;
	timing_usec["depth_usec"] = (int64_t)depth_usec;
	timing_usec["depth_gpu_readback_usec"] = (int64_t)depth_gpu_readback_usec;
	timing_usec["depth_encode_usec"] = (int64_t)depth_encode_usec;
	timing_usec["depth_stats_usec"] = (int64_t)depth_stats_usec;
	timing_usec["normal_usec"] = (int64_t)normal_usec;
	timing_usec["normal_gpu_readback_usec"] = (int64_t)normal_gpu_readback_usec;
	timing_usec["normal_encode_usec"] = (int64_t)normal_encode_usec;
	timing_usec["normal_stats_usec"] = (int64_t)normal_stats_usec;
	timing_usec["node_id_mask_usec"] = (int64_t)node_id_mask_usec;
	timing_usec["node_id_mask_gpu_readback_usec"] = (int64_t)node_id_mask_gpu_readback_usec;
	timing_usec["node_id_mask_encode_usec"] = (int64_t)node_id_mask_encode_usec;
	timing_usec["node_id_mask_stats_usec"] = (int64_t)node_id_mask_stats_usec;
	if (!gpu_timestamps.is_empty()) {
		timing_usec["gpu_timestamps"] = gpu_timestamps;
	}

	Dictionary res_dict;
	res_dict["scene_path"] = current_scene_path;
	res_dict["ticks_executed"] = ticks;
	res_dict["total_ticks"] = total_ticks;
	res_dict["sim_time"] = sim_time;
	res_dict["elapsed_ms"] = step_elapsed_ms;
	res_dict["timing_usec"] = timing_usec;
	res_dict["output_dir"] = out_dir;
	res_dict["prefix"] = prefix;
	res_dict["captures"] = captures_dict;
	if (!legend_dict.is_empty()) {
		res_dict["legend"] = legend_dict;
	}
	res_dict["error_count"] = accumulated_diags.size();
	res_dict["diagnostics"] = all_captured_diags;

	AuthoringOpResult op = AuthoringOpResult::success(res_dict);
	op.diagnostics = accumulated_diags;
	op.artifacts = artifacts;
	return op;
}

AuthoringOpResult SimCaptureService::_cmd_stop(const Dictionary &p_args, AuthoringContext &p_ctx) {
	bool was_running = _has_live_sim();
	_stop_sim();

	Dictionary res;
	res["stopped"] = true;
	res["was_running"] = was_running;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SimCaptureService::_cmd_query_tree(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.query_tree", "No simulation is running.");
	}

	String root_path = p_args.get("root_path", String("."));
	int max_depth = CLAMP((int)p_args.get("max_depth", 16), 0, 64);
	Node *start_node = _resolve_sim_node(root_path);
	if (!start_node) {
		return AuthoringOpResult::failure("NODE_NOT_FOUND", root_path, "Node '" + root_path + "' not found in running simulation.");
	}

	Vector<String> props;
	if (p_args.has("properties") && p_args["properties"].get_type() == Variant::ARRAY) {
		Array pa = p_args["properties"];
		for (int i = 0; i < pa.size(); i++) {
			props.push_back(String(pa[i]));
		}
	}

	Dictionary res;
	res["scene_path"] = current_scene_path;
	res["total_ticks"] = total_ticks;
	res["sim_time"] = sim_time;
	res["tree"] = _node_to_tree_dict(start_node, sim_root, 0, max_depth, props);
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SimCaptureService::_cmd_query_node(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.query_node", "No simulation is running.");
	}

	String node_path = p_args.get("node_path", String("."));
	Node *node = _resolve_sim_node(node_path);
	if (!node) {
		return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, "Node '" + node_path + "' not found in running simulation.");
	}

	Vector<String> props;
	if (p_args.has("properties") && p_args["properties"].get_type() == Variant::ARRAY) {
		Array pa = p_args["properties"];
		for (int i = 0; i < pa.size(); i++) {
			props.push_back(String(pa[i]));
		}
	}

	Dictionary res = _node_to_detail_dict(node, sim_root, props);
	res["total_ticks"] = total_ticks;
	res["sim_time"] = sim_time;
	return AuthoringOpResult::success(res);
}

AuthoringOpResult SimCaptureService::_cmd_query_physics(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.query_physics", "No simulation is running.");
	}

	String space_kind = String(p_args.get("space", String("3d"))).to_lower();
	String query_type = String(p_args.get("query_type", String("ray"))).to_lower();
	uint32_t mask = (uint32_t)(int64_t)p_args.get("collision_mask", (int64_t)UINT32_MAX);
	bool collide_bodies = bool(p_args.get("collide_with_bodies", true));
	bool collide_areas = bool(p_args.get("collide_with_areas", false));
	bool hit_inside = bool(p_args.get("hit_from_inside", false));
	int max_results = CLAMP((int)p_args.get("max_results", 32), 1, 256);

	if (space_kind == "3d") {
#ifdef PHYSICS_3D_DISABLED
		return AuthoringOpResult::failure("UNSUPPORTED", "sim.query_physics", "3D physics is disabled in this build.");
#else
		Ref<World3D> w3 = sim_viewport->find_world_3d();
		if (w3.is_null()) {
			return AuthoringOpResult::failure("PHYSICS_UNAVAILABLE", "sim.query_physics", "Simulation viewport has no World3D.");
		}
		if (PhysicsServer3D::get_singleton()) {
			PhysicsServer3D::get_singleton()->sync();
		}
		PhysicsDirectSpaceState3D *space = w3->get_direct_space_state();
		if (!space) {
			if (PhysicsServer3D::get_singleton()) {
				PhysicsServer3D::get_singleton()->end_sync();
			}
			return AuthoringOpResult::failure("PHYSICS_UNAVAILABLE", "sim.query_physics", "World3D direct space state is unavailable.");
		}

		Dictionary res;
		res["space"] = "3d";
		res["query_type"] = query_type;

		if (query_type == "ray") {
			Vector3 from, to;
			if (!p_args.has("from") || !_parse_vec3(p_args["from"], from) || !p_args.has("to") || !_parse_vec3(p_args["to"], to)) {
				if (PhysicsServer3D::get_singleton()) {
					PhysicsServer3D::get_singleton()->end_sync();
				}
				return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "3D ray query requires 'from' and 'to' [x,y,z] vectors.");
			}
			PhysicsServer3DTypes::RayParameters params;
			params.from = from;
			params.to = to;
			params.collision_mask = mask;
			params.collide_with_bodies = collide_bodies;
			params.collide_with_areas = collide_areas;
			params.hit_from_inside = hit_inside;

			PhysicsServer3DTypes::RayResult rr;
			bool hit = space->intersect_ray(params, rr);
			if (PhysicsServer3D::get_singleton()) {
				PhysicsServer3D::get_singleton()->end_sync();
			}

			res["hit"] = hit;
			if (hit) {
				res["position"] = ProtocolSchema::to_json_compatible(rr.position);
				res["normal"] = ProtocolSchema::to_json_compatible(rr.normal);
				res["collider_id"] = (int64_t)rr.collider_id;
				res["shape"] = rr.shape;
				res["face_index"] = rr.face_index;
				Object *col = rr.get_collider();
				if (col) {
					res["collider_class"] = col->get_class();
					if (Node *cn = Object::cast_to<Node>(col)) {
						res["collider_path"] = _relative_sim_path(cn, sim_root);
					}
				}
			}
			return AuthoringOpResult::success(res);
		} else if (query_type == "point") {
			Vector3 pos;
			if (!p_args.has("position") || !_parse_vec3(p_args["position"], pos)) {
				if (PhysicsServer3D::get_singleton()) {
					PhysicsServer3D::get_singleton()->end_sync();
				}
				return AuthoringOpResult::failure("INVALID_ARGS", "position", "3D point query requires 'position' [x,y,z].");
			}
			PhysicsServer3DTypes::PointParameters params;
			params.position = pos;
			params.collision_mask = mask;
			params.collide_with_bodies = collide_bodies;
			params.collide_with_areas = collide_areas;

			Vector<PhysicsServer3DTypes::ShapeResult> sr;
			sr.resize(max_results);
			int hits = space->intersect_point(params, sr.ptrw(), max_results);
			if (PhysicsServer3D::get_singleton()) {
				PhysicsServer3D::get_singleton()->end_sync();
			}

			Array hits_arr;
			for (int i = 0; i < hits; i++) {
				Dictionary hd;
				hd["collider_id"] = (int64_t)sr[i].collider_id;
				hd["shape"] = sr[i].shape;
				Object *col = sr[i].get_collider();
				if (col) {
					hd["collider_class"] = col->get_class();
					if (Node *cn = Object::cast_to<Node>(col)) {
						hd["collider_path"] = _relative_sim_path(cn, sim_root);
					}
				}
				hits_arr.push_back(hd);
			}
			res["hit_count"] = hits;
			res["hits"] = hits_arr;
			return AuthoringOpResult::success(res);
		} else {
			if (PhysicsServer3D::get_singleton()) {
				PhysicsServer3D::get_singleton()->end_sync();
			}
			return AuthoringOpResult::failure("INVALID_ARGS", "query_type", "Unsupported query_type '" + query_type + "'. Expected 'ray' or 'point'.");
		}
#endif
	} else if (space_kind == "2d") {
#ifdef PHYSICS_2D_DISABLED
		return AuthoringOpResult::failure("UNSUPPORTED", "sim.query_physics", "2D physics is disabled in this build.");
#else
		Ref<World2D> w2 = sim_viewport->find_world_2d();
		if (w2.is_null()) {
			return AuthoringOpResult::failure("PHYSICS_UNAVAILABLE", "sim.query_physics", "Simulation viewport has no World2D.");
		}
		if (PhysicsServer2D::get_singleton()) {
			PhysicsServer2D::get_singleton()->sync();
		}
		PhysicsDirectSpaceState2D *space = w2->get_direct_space_state();
		if (!space) {
			if (PhysicsServer2D::get_singleton()) {
				PhysicsServer2D::get_singleton()->end_sync();
			}
			return AuthoringOpResult::failure("PHYSICS_UNAVAILABLE", "sim.query_physics", "World2D direct space state is unavailable.");
		}

		Dictionary res;
		res["space"] = "2d";
		res["query_type"] = query_type;

		if (query_type == "ray") {
			Vector2 from, to;
			if (!p_args.has("from") || !_parse_vec2(p_args["from"], from) || !p_args.has("to") || !_parse_vec2(p_args["to"], to)) {
				if (PhysicsServer2D::get_singleton()) {
					PhysicsServer2D::get_singleton()->end_sync();
				}
				return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "2D ray query requires 'from' and 'to' [x,y] vectors.");
			}
			PhysicsServer2DTypes::RayParameters params;
			params.from = from;
			params.to = to;
			params.collision_mask = mask;
			params.collide_with_bodies = collide_bodies;
			params.collide_with_areas = collide_areas;
			params.hit_from_inside = hit_inside;

			PhysicsServer2DTypes::RayResult rr;
			bool hit = space->intersect_ray(params, rr);
			if (PhysicsServer2D::get_singleton()) {
				PhysicsServer2D::get_singleton()->end_sync();
			}

			res["hit"] = hit;
			if (hit) {
				res["position"] = ProtocolSchema::to_json_compatible(rr.position);
				res["normal"] = ProtocolSchema::to_json_compatible(rr.normal);
				res["collider_id"] = (int64_t)rr.collider_id;
				res["shape"] = rr.shape;
				Object *col = rr.get_collider();
				if (col) {
					res["collider_class"] = col->get_class();
					if (Node *cn = Object::cast_to<Node>(col)) {
						res["collider_path"] = _relative_sim_path(cn, sim_root);
					}
				}
			}
			return AuthoringOpResult::success(res);
		} else if (query_type == "point") {
			Vector2 pos;
			if (!p_args.has("position") || !_parse_vec2(p_args["position"], pos)) {
				if (PhysicsServer2D::get_singleton()) {
					PhysicsServer2D::get_singleton()->end_sync();
				}
				return AuthoringOpResult::failure("INVALID_ARGS", "position", "2D point query requires 'position' [x,y].");
			}
			PhysicsServer2DTypes::PointParameters params;
			params.position = pos;
			params.collision_mask = mask;
			params.collide_with_bodies = collide_bodies;
			params.collide_with_areas = collide_areas;

			Vector<PhysicsServer2DTypes::ShapeResult> sr;
			sr.resize(max_results);
			int hits = space->intersect_point(params, sr.ptrw(), max_results);
			if (PhysicsServer2D::get_singleton()) {
				PhysicsServer2D::get_singleton()->end_sync();
			}

			Array hits_arr;
			for (int i = 0; i < hits; i++) {
				Dictionary hd;
				hd["collider_id"] = (int64_t)sr[i].collider_id;
				hd["shape"] = sr[i].shape;
				Object *col = sr[i].get_collider();
				if (col) {
					hd["collider_class"] = col->get_class();
					if (Node *cn = Object::cast_to<Node>(col)) {
						hd["collider_path"] = _relative_sim_path(cn, sim_root);
					}
				}
				hits_arr.push_back(hd);
			}
			res["hit_count"] = hits;
			res["hits"] = hits_arr;
			return AuthoringOpResult::success(res);
		} else {
			if (PhysicsServer2D::get_singleton()) {
				PhysicsServer2D::get_singleton()->end_sync();
			}
			return AuthoringOpResult::failure("INVALID_ARGS", "query_type", "Unsupported query_type '" + query_type + "'. Expected 'ray' or 'point'.");
		}
#endif
	}

	return AuthoringOpResult::failure("INVALID_ARGS", "space", "Unsupported space '" + space_kind + "'. Expected '3d' or '2d'.");
}

AuthoringOpResult SimCaptureService::_cmd_eval(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!_has_live_sim()) {
		return AuthoringOpResult::failure("SIM_NOT_RUNNING", "sim.eval", "No simulation is running.");
	}

	String node_path = p_args.get("node_path", String("."));
	Node *node = _resolve_sim_node(node_path);
	if (!node) {
		return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, "Node '" + node_path + "' not found in running simulation.");
	}

	uint64_t seq_before = DebuggerService::get_singleton() ? DebuggerService::get_singleton()->get_current_diagnostic_seq() : 0;

	String method = p_args.get("method", String());
	String expr_str = p_args.get("expression", String());

	if (!method.is_empty()) {
		if (!node->has_method(method)) {
			return AuthoringOpResult::failure("METHOD_NOT_FOUND", node_path + "." + method, "Node does not have method '" + method + "'.");
		}
		Array call_args = p_args.has("args") && p_args["args"].get_type() == Variant::ARRAY ? Array(p_args["args"]) : Array();
		Variant ret = node->callv(method, call_args);

		Dictionary res;
		res["node_path"] = _relative_sim_path(node, sim_root);
		res["method"] = method;
		res["value"] = ProtocolSchema::to_json_compatible(ret);

		AuthoringOpResult op = AuthoringOpResult::success(res);
		if (DebuggerService::get_singleton()) {
			Vector<DebuggerService::CapturedDiagnostic> diags = DebuggerService::get_singleton()->get_diagnostics_since(seq_before, true, "in_process");
			Array da;
			for (int i = 0; i < diags.size(); i++) {
				da.push_back(diags[i].to_dict());
				if (diags[i].severity != "warning") {
					op.diagnostics.push_back(diags[i].to_authoring_diagnostic(p_ctx.current_op_index));
				}
			}
			res["diagnostics"] = da;
			op.result = res;
		}
		return op;
	}

	if (!expr_str.is_empty()) {
		Ref<Expression> expr;
		expr.instantiate();
		Error perr = expr->parse(expr_str);
		if (perr != OK) {
			return AuthoringOpResult::failure("EVAL_PARSE_ERROR", expr_str, "Expression parse error: " + expr->get_error_text());
		}
		Variant ret = expr->execute(Array(), node, true, false);
		if (expr->has_execute_failed()) {
			return AuthoringOpResult::failure("EVAL_EXEC_ERROR", expr_str, "Expression execution failed: " + expr->get_error_text());
		}

		Dictionary res;
		res["node_path"] = _relative_sim_path(node, sim_root);
		res["expression"] = expr_str;
		res["value"] = ProtocolSchema::to_json_compatible(ret);

		AuthoringOpResult op = AuthoringOpResult::success(res);
		if (DebuggerService::get_singleton()) {
			Vector<DebuggerService::CapturedDiagnostic> diags = DebuggerService::get_singleton()->get_diagnostics_since(seq_before, true, "in_process");
			Array da;
			for (int i = 0; i < diags.size(); i++) {
				da.push_back(diags[i].to_dict());
				if (diags[i].severity != "warning") {
					op.diagnostics.push_back(diags[i].to_authoring_diagnostic(p_ctx.current_op_index));
				}
			}
			res["diagnostics"] = da;
			op.result = res;
		}
		return op;
	}

	return AuthoringOpResult::failure("INVALID_ARGS", "sim.eval", "Provide either 'expression' or 'method'.");
}

void register_sim_capture_service() {
	AuthoringServiceRegistry::register_service(memnew(SimCaptureService));
}
