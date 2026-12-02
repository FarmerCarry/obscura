/**************************************************************************/
/*  animation_service.cpp                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "animation_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/templates/hash_set.h"
#include "core/templates/pair.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/node_3d.h"
#include "scene/animation/animation_player.h"
#include "scene/main/node.h"
#include "scene/resources/animation.h"
#include "scene/resources/animation_library.h"
#include "scene/resources/packed_scene.h"
#include "scene/resources/audio/audio_stream.h"

namespace AnimationServiceInternal {

static String resolve_abs_path(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session) {
		return p_ctx.session->resolve_path(p_path);
	}
	if (p_path.begins_with("res://") || p_path.begins_with("user://")) {
		return ProjectSettings::get_singleton()->globalize_path(p_path);
	}
	if (!p_ctx.project_root.is_empty() && p_path.is_relative_path()) {
		return p_ctx.project_root.path_join(p_path);
	}
	return p_path;
}

static String resolve_res_path(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session) {
		return p_ctx.session->to_res_path(p_path);
	}
	if (p_path.begins_with("res://")) {
		return p_path;
	}
	return ProjectSettings::get_singleton()->localize_path(p_path);
}

static void record_dir_chain(AuthoringContext &p_ctx, const String &p_abs_dir) {
	if (p_abs_dir.is_empty() || DirAccess::dir_exists_absolute(p_abs_dir)) {
		return;
	}
	Vector<String> missing;
	String cur = p_abs_dir;
	while (!cur.is_empty() && !DirAccess::dir_exists_absolute(cur)) {
		missing.push_back(cur);
		String parent = cur.get_base_dir();
		if (parent == cur) {
			break;
		}
		cur = parent;
	}
	DirAccess::make_dir_recursive_absolute(p_abs_dir);
	if (p_ctx.session) {
		for (int i = missing.size() - 1; i >= 0; i--) {
			p_ctx.session->transaction().record_dir_creation(missing[i]);
		}
	}
}

static Node *resolve_node_in_scene(Node *p_root, const String &p_node_path) {
	if (!p_root) {
		return nullptr;
	}
	String trimmed = p_node_path.strip_edges();
	if (trimmed.is_empty() || trimmed == "." || trimmed == "/root") {
		return p_root;
	}
	if (trimmed == p_root->get_name()) {
		return p_root;
	}
	String rel = trimmed;
	if (rel.begins_with("./")) {
		rel = rel.substr(2);
	} else if (rel.begins_with(String(p_root->get_name()) + "/")) {
		rel = rel.substr(String(p_root->get_name()).length() + 1);
	}
	return p_root->get_node_or_null(NodePath(rel));
}

static Node *resolve_animation_root(AnimationPlayer *p_player, Node *p_scene_root) {
	if (!p_player) {
		return p_scene_root;
	}
	NodePath rp = p_player->get_root_node();
	if (!rp.is_empty()) {
		Node *n = p_player->get_node_or_null(rp);
		if (n) {
			return n;
		}
	}
	return p_player->get_parent() ? p_player->get_parent() : p_scene_root;
}

static bool parse_vec2(const Variant &p_val, Vector2 &r_out) {
	if (p_val.get_type() == Variant::VECTOR2) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array a = p_val;
		if (a.size() >= 2) {
			r_out = Vector2((real_t)(double)a[0], (real_t)(double)a[1]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y")) {
			r_out = Vector2((real_t)(double)d["x"], (real_t)(double)d["y"]);
			return true;
		}
	}
	return false;
}

static bool parse_vec3(const Variant &p_val, Vector3 &r_out) {
	if (p_val.get_type() == Variant::VECTOR3) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array a = p_val;
		if (a.size() >= 3) {
			r_out = Vector3((real_t)(double)a[0], (real_t)(double)a[1], (real_t)(double)a[2]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y") && d.has("z")) {
			r_out = Vector3((real_t)(double)d["x"], (real_t)(double)d["y"], (real_t)(double)d["z"]);
			return true;
		}
	}
	return false;
}

static bool parse_quat(const Variant &p_val, Quaternion &r_out) {
	if (p_val.get_type() == Variant::QUATERNION) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array a = p_val;
		if (a.size() >= 4) {
			r_out = Quaternion((real_t)(double)a[0], (real_t)(double)a[1], (real_t)(double)a[2], (real_t)(double)a[3]).normalized();
			return true;
		}
		if (a.size() == 3) {
			// Interpret 3-element array as Euler radians.
			r_out = Quaternion::from_euler(Vector3((real_t)(double)a[0], (real_t)(double)a[1], (real_t)(double)a[2]));
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y") && d.has("z") && d.has("w")) {
			r_out = Quaternion((real_t)(double)d["x"], (real_t)(double)d["y"], (real_t)(double)d["z"], (real_t)(double)d["w"]).normalized();
			return true;
		}
		if (d.has("euler_deg")) {
			Vector3 deg;
			if (parse_vec3(d["euler_deg"], deg)) {
				r_out = Quaternion::from_euler(Vector3(Math::deg_to_rad(deg.x), Math::deg_to_rad(deg.y), Math::deg_to_rad(deg.z)));
				return true;
			}
		}
		if (d.has("euler_rad")) {
			Vector3 rad;
			if (parse_vec3(d["euler_rad"], rad)) {
				r_out = Quaternion::from_euler(rad);
				return true;
			}
		}
	}
	return false;
}

static bool parse_track_type(const String &p_str, Animation::TrackType &r_type) {
	String s = p_str.to_lower().strip_edges();
	if (s == "value") {
		r_type = Animation::TYPE_VALUE;
		return true;
	} else if (s == "position_3d" || s == "position3d") {
		r_type = Animation::TYPE_POSITION_3D;
		return true;
	} else if (s == "rotation_3d" || s == "rotation3d") {
		r_type = Animation::TYPE_ROTATION_3D;
		return true;
	} else if (s == "scale_3d" || s == "scale3d") {
		r_type = Animation::TYPE_SCALE_3D;
		return true;
	} else if (s == "blend_shape" || s == "blendshape") {
		r_type = Animation::TYPE_BLEND_SHAPE;
		return true;
	} else if (s == "method") {
		r_type = Animation::TYPE_METHOD;
		return true;
	} else if (s == "bezier") {
		r_type = Animation::TYPE_BEZIER;
		return true;
	} else if (s == "audio") {
		r_type = Animation::TYPE_AUDIO;
		return true;
	} else if (s == "animation") {
		r_type = Animation::TYPE_ANIMATION;
		return true;
	}
	return false;
}

static String track_type_to_string(Animation::TrackType p_type) {
	switch (p_type) {
		case Animation::TYPE_VALUE:
			return "value";
		case Animation::TYPE_POSITION_3D:
			return "position_3d";
		case Animation::TYPE_ROTATION_3D:
			return "rotation_3d";
		case Animation::TYPE_SCALE_3D:
			return "scale_3d";
		case Animation::TYPE_BLEND_SHAPE:
			return "blend_shape";
		case Animation::TYPE_METHOD:
			return "method";
		case Animation::TYPE_BEZIER:
			return "bezier";
		case Animation::TYPE_AUDIO:
			return "audio";
		case Animation::TYPE_ANIMATION:
			return "animation";
	}
	return "value";
}

static bool parse_interpolation(const String &p_str, Animation::InterpolationType &r_interp) {
	String s = p_str.to_lower().strip_edges();
	if (s == "nearest") {
		r_interp = Animation::INTERPOLATION_NEAREST;
		return true;
	} else if (s == "linear") {
		r_interp = Animation::INTERPOLATION_LINEAR;
		return true;
	} else if (s == "cubic") {
		r_interp = Animation::INTERPOLATION_CUBIC;
		return true;
	} else if (s == "linear_angle") {
		r_interp = Animation::INTERPOLATION_LINEAR_ANGLE;
		return true;
	} else if (s == "cubic_angle") {
		r_interp = Animation::INTERPOLATION_CUBIC_ANGLE;
		return true;
	} else if (s == "makima") {
		r_interp = Animation::INTERPOLATION_MAKIMA;
		return true;
	} else if (s == "makima_angle") {
		r_interp = Animation::INTERPOLATION_MAKIMA_ANGLE;
		return true;
	}
	return false;
}

static String interpolation_to_string(Animation::InterpolationType p_interp) {
	switch (p_interp) {
		case Animation::INTERPOLATION_NEAREST:
			return "nearest";
		case Animation::INTERPOLATION_LINEAR:
			return "linear";
		case Animation::INTERPOLATION_CUBIC:
			return "cubic";
		case Animation::INTERPOLATION_LINEAR_ANGLE:
			return "linear_angle";
		case Animation::INTERPOLATION_CUBIC_ANGLE:
			return "cubic_angle";
		case Animation::INTERPOLATION_MAKIMA:
			return "makima";
		case Animation::INTERPOLATION_MAKIMA_ANGLE:
			return "makima_angle";
	}
	return "linear";
}

static bool parse_update_mode(const String &p_str, Animation::UpdateMode &r_mode) {
	String s = p_str.to_lower().strip_edges();
	if (s == "continuous") {
		r_mode = Animation::UPDATE_CONTINUOUS;
		return true;
	} else if (s == "discrete") {
		r_mode = Animation::UPDATE_DISCRETE;
		return true;
	} else if (s == "capture") {
		r_mode = Animation::UPDATE_CAPTURE;
		return true;
	}
	return false;
}

static String update_mode_to_string(Animation::UpdateMode p_mode) {
	switch (p_mode) {
		case Animation::UPDATE_CONTINUOUS:
			return "continuous";
		case Animation::UPDATE_DISCRETE:
			return "discrete";
		case Animation::UPDATE_CAPTURE:
			return "capture";
	}
	return "continuous";
}

static bool parse_loop_mode(const Variant &p_val, Animation::LoopMode &r_mode) {
	if (p_val.get_type() == Variant::INT) {
		int v = (int)p_val;
		if (v >= Animation::LOOP_NONE && v <= Animation::LOOP_PINGPONG) {
			r_mode = (Animation::LoopMode)v;
			return true;
		}
		return false;
	}
	String s = String(p_val).to_lower().strip_edges();
	if (s == "none" || s == "loop_none") {
		r_mode = Animation::LOOP_NONE;
		return true;
	} else if (s == "linear" || s == "loop_linear" || s == "loop") {
		r_mode = Animation::LOOP_LINEAR;
		return true;
	} else if (s == "pingpong" || s == "loop_pingpong" || s == "ping_pong") {
		r_mode = Animation::LOOP_PINGPONG;
		return true;
	}
	return false;
}

static String loop_mode_to_string(Animation::LoopMode p_mode) {
	switch (p_mode) {
		case Animation::LOOP_NONE:
			return "none";
		case Animation::LOOP_LINEAR:
			return "linear";
		case Animation::LOOP_PINGPONG:
			return "pingpong";
	}
	return "none";
}

static bool parse_variant_type_hint(const String &p_name, Variant::Type &r_type) {
	String s = p_name.to_lower().strip_edges();
	if (s == "bool" || s == "boolean") {
		r_type = Variant::BOOL;
		return true;
	} else if (s == "int" || s == "integer") {
		r_type = Variant::INT;
		return true;
	} else if (s == "float" || s == "number") {
		r_type = Variant::FLOAT;
		return true;
	} else if (s == "string") {
		r_type = Variant::STRING;
		return true;
	} else if (s == "stringname" || s == "string_name") {
		r_type = Variant::STRING_NAME;
		return true;
	} else if (s == "nodepath" || s == "node_path") {
		r_type = Variant::NODE_PATH;
		return true;
	} else if (s == "vector2") {
		r_type = Variant::VECTOR2;
		return true;
	} else if (s == "vector2i") {
		r_type = Variant::VECTOR2I;
		return true;
	} else if (s == "vector3") {
		r_type = Variant::VECTOR3;
		return true;
	} else if (s == "vector3i") {
		r_type = Variant::VECTOR3I;
		return true;
	} else if (s == "vector4") {
		r_type = Variant::VECTOR4;
		return true;
	} else if (s == "vector4i") {
		r_type = Variant::VECTOR4I;
		return true;
	} else if (s == "rect2") {
		r_type = Variant::RECT2;
		return true;
	} else if (s == "rect2i") {
		r_type = Variant::RECT2I;
		return true;
	} else if (s == "quaternion" || s == "quat") {
		r_type = Variant::QUATERNION;
		return true;
	} else if (s == "color") {
		r_type = Variant::COLOR;
		return true;
	} else if (s == "basis") {
		r_type = Variant::BASIS;
		return true;
	} else if (s == "transform2d") {
		r_type = Variant::TRANSFORM2D;
		return true;
	} else if (s == "transform3d") {
		r_type = Variant::TRANSFORM3D;
		return true;
	} else if (s == "array") {
		r_type = Variant::ARRAY;
		return true;
	} else if (s == "dictionary") {
		r_type = Variant::DICTIONARY;
		return true;
	}
	return false;
}

static bool convert_json_value_for_track(const Variant &p_raw, Variant::Type p_expected_type, Variant &r_out, String &r_err) {
	Variant::Type target_type = p_expected_type;
	Variant raw_val = p_raw;

	// Support explicit typed wrapper {"$type": "Vector2", "value": [1, 2]}.
	if (raw_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = raw_val;
		if (d.has("$type") && d.has("value")) {
			Variant::Type explicit_t = Variant::NIL;
			if (!parse_variant_type_hint(String(d["$type"]), explicit_t)) {
				r_err = vformat("Unknown $type '%s'.", String(d["$type"]));
				return false;
			}
			target_type = explicit_t;
			raw_val = d["value"];
		}
	}

	if (target_type != Variant::NIL) {
		if (target_type == Variant::QUATERNION) {
			Quaternion q;
			if (parse_quat(raw_val, q)) {
				r_out = q;
				return true;
			}
		}
		if (ProtocolSchema::from_json_compatible(raw_val, target_type, r_out, PROPERTY_HINT_NONE, String(), &r_err)) {
			return true;
		}
		return false;
	}

	// Infer common math types from JSON dictionaries when no static property type is available.
	if (raw_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = raw_val;
		if (d.size() == 2 && d.has("x") && d.has("y")) {
			r_out = Vector2((real_t)(double)d["x"], (real_t)(double)d["y"]);
			return true;
		}
		if (d.size() == 3 && d.has("x") && d.has("y") && d.has("z")) {
			r_out = Vector3((real_t)(double)d["x"], (real_t)(double)d["y"], (real_t)(double)d["z"]);
			return true;
		}
		if (d.size() == 4 && d.has("x") && d.has("y") && d.has("z") && d.has("w")) {
			r_out = Quaternion((real_t)(double)d["x"], (real_t)(double)d["y"], (real_t)(double)d["z"], (real_t)(double)d["w"]);
			return true;
		}
		if ((d.size() == 3 || d.size() == 4) && d.has("r") && d.has("g") && d.has("b")) {
			r_out = Color((float)(double)d["r"], (float)(double)d["g"], (float)(double)d["b"], d.has("a") ? (float)(double)d["a"] : 1.0f);
			return true;
		}
	}

	r_out = raw_val;
	return true;
}

struct AnimTarget {
	bool is_scene = false;
	String res_path;
	String abs_path;
	String node_path;
	String library_name;
	String animation_name;
	Node *scene_root = nullptr;
	bool owned_by_session = false;
	AnimationPlayer *player = nullptr;
	Ref<AnimationLibrary> library;
	Ref<Animation> animation;
	bool newly_created_resource = false;

	void release() {
		if (scene_root && !owned_by_session) {
			memdelete(scene_root);
		}
		scene_root = nullptr;
		player = nullptr;
		library.unref();
		animation.unref();
	}

	~AnimTarget() {
		release();
	}
};

static bool open_scene_player(AuthoringContext &p_ctx, const Dictionary &p_args, AnimTarget &r_target, AuthoringOpResult &r_err) {
	String scene_path = p_args.get("scene_path", "");
	r_target.is_scene = true;
	r_target.res_path = resolve_res_path(p_ctx, scene_path);
	r_target.abs_path = resolve_abs_path(p_ctx, scene_path);
	r_target.node_path = p_args.get("node_path", ".");

	if (p_ctx.session && p_ctx.session->has_open_scene(r_target.res_path)) {
		r_target.scene_root = p_ctx.session->get_open_scene(r_target.res_path);
		r_target.owned_by_session = true;
	} else {
		if (!FileAccess::exists(r_target.abs_path) && !ResourceLoader::exists(r_target.res_path)) {
			r_err = AuthoringOpResult::failure("SCENE_NOT_FOUND", scene_path, vformat("Scene file not found: %s", scene_path));
			return false;
		}
		Ref<PackedScene> ps = ResourceLoader::load(r_target.res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (ps.is_null()) {
			r_err = AuthoringOpResult::failure("SCENE_LOAD_FAILED", scene_path, vformat("Failed to load PackedScene: %s", scene_path));
			return false;
		}
		r_target.scene_root = ps->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
		r_target.owned_by_session = false;
	}

	if (!r_target.scene_root) {
		r_err = AuthoringOpResult::failure("SCENE_INSTANTIATE_FAILED", scene_path, "Failed to instantiate PackedScene.");
		return false;
	}

	Node *node = resolve_node_in_scene(r_target.scene_root, r_target.node_path);
	if (!node) {
		r_err = AuthoringOpResult::failure("NODE_NOT_FOUND", r_target.node_path, vformat("Node not found in scene '%s': %s", r_target.res_path, r_target.node_path));
		return false;
	}
	r_target.player = Object::cast_to<AnimationPlayer>(node);
	if (!r_target.player) {
		r_err = AuthoringOpResult::failure("INVALID_NODE_TYPE", r_target.node_path, vformat("Node '%s' is '%s', expected AnimationPlayer.", r_target.node_path, node->get_class()));
		return false;
	}
	return true;
}

static void split_lib_and_anim(const Dictionary &p_args, String &r_lib_name, String &r_anim_name) {
	r_lib_name = p_args.get("library_name", "");
	r_anim_name = p_args.get("animation_name", p_args.get("name", ""));
	if (r_lib_name.is_empty() && r_anim_name.contains("/")) {
		int slash = r_anim_name.find("/");
		r_lib_name = r_anim_name.substr(0, slash);
		r_anim_name = r_anim_name.substr(slash + 1);
	}
}

static bool open_animation_target(AuthoringContext &p_ctx, const Dictionary &p_args, bool p_create_if_missing, AnimTarget &r_target, AuthoringOpResult &r_err) {
	String scene_path = p_args.get("scene_path", "");
	String res_path_arg = p_args.get("resource_path", p_args.get("animation_path", p_args.get("path", "")));

	if (!scene_path.is_empty()) {
		if (!open_scene_player(p_ctx, p_args, r_target, r_err)) {
			return false;
		}
		split_lib_and_anim(p_args, r_target.library_name, r_target.animation_name);
		if (r_target.animation_name.is_empty()) {
			r_err = AuthoringOpResult::failure("INVALID_ARGS", "animation_name", "Missing required 'animation_name' for AnimationPlayer target.");
			return false;
		}

		StringName lib_sn(r_target.library_name);
		StringName anim_sn(r_target.animation_name);

		if (r_target.player->has_animation_library(lib_sn)) {
			r_target.library = r_target.player->get_animation_library(lib_sn);
		} else if (p_create_if_missing) {
			r_target.library.instantiate();
			r_target.player->add_animation_library(lib_sn, r_target.library);
		} else {
			r_err = AuthoringOpResult::failure("LIBRARY_NOT_FOUND", r_target.library_name, vformat("AnimationPlayer has no library '%s'.", r_target.library_name));
			return false;
		}

		if (r_target.library->has_animation(anim_sn)) {
			r_target.animation = r_target.library->get_animation(anim_sn);
		} else if (p_create_if_missing) {
			r_target.animation.instantiate();
			r_target.library->add_animation(anim_sn, r_target.animation);
		} else {
			r_err = AuthoringOpResult::failure("ANIMATION_NOT_FOUND", r_target.animation_name, vformat("Animation '%s' not found in library '%s'.", r_target.animation_name, r_target.library_name));
			return false;
		}
		return true;
	}

	if (!res_path_arg.is_empty()) {
		r_target.is_scene = false;
		r_target.res_path = resolve_res_path(p_ctx, res_path_arg);
		r_target.abs_path = resolve_abs_path(p_ctx, res_path_arg);
		r_target.animation_name = p_args.get("animation_name", r_target.res_path.get_file().get_basename());

		if (FileAccess::exists(r_target.abs_path) || ResourceLoader::exists(r_target.res_path)) {
			Ref<Resource> res = ResourceLoader::load(r_target.res_path, "", ResourceFormatLoader::CACHE_MODE_REPLACE);
			Ref<Animation> anim = res;
			if (anim.is_valid()) {
				r_target.animation = anim;
				return true;
			}
			Ref<AnimationLibrary> lib = res;
			if (lib.is_valid()) {
				r_target.library = lib;
				String anim_name = p_args.get("animation_name", p_args.get("name", ""));
				if (anim_name.is_empty()) {
					r_err = AuthoringOpResult::failure("INVALID_ARGS", "animation_name", "Target resource is an AnimationLibrary; specify 'animation_name'.");
					return false;
				}
				r_target.animation_name = anim_name;
				StringName anim_sn(anim_name);
				if (lib->has_animation(anim_sn)) {
					r_target.animation = lib->get_animation(anim_sn);
				} else if (p_create_if_missing) {
					r_target.animation.instantiate();
					lib->add_animation(anim_sn, r_target.animation);
				} else {
					r_err = AuthoringOpResult::failure("ANIMATION_NOT_FOUND", anim_name, vformat("Animation '%s' not found in library '%s'.", anim_name, r_target.res_path));
					return false;
				}
				return true;
			}
			r_err = AuthoringOpResult::failure("INVALID_RESOURCE_TYPE", res_path_arg, vformat("Resource is neither Animation nor AnimationLibrary: %s", res_path_arg));
			return false;
		} else if (p_create_if_missing) {
			r_target.animation.instantiate();
			r_target.newly_created_resource = true;
			return true;
		} else {
			r_err = AuthoringOpResult::failure("RESOURCE_NOT_FOUND", res_path_arg, vformat("Animation resource not found: %s", res_path_arg));
			return false;
		}
	}

	r_err = AuthoringOpResult::failure("INVALID_ARGS", "anim", "Specify either 'scene_path' (+ 'node_path' & 'animation_name') or 'resource_path'.");
	return false;
}

static Error save_anim_target(AuthoringContext &p_ctx, AnimTarget &p_target) {
	if (p_ctx.dry_run) {
		return OK;
	}

	if (p_target.is_scene) {
		record_dir_chain(p_ctx, p_target.abs_path.get_base_dir());
		if (p_ctx.session) {
			p_ctx.session->transaction().record_file_mutation(p_target.abs_path);
			p_ctx.session->transaction().record_resource_cache_touch(p_target.res_path);
		}
		// If library or animation is backed by an external .tres file, save it too.
		if (p_target.library.is_valid()) {
			String lib_path = p_target.library->get_path();
			if (!lib_path.is_empty() && !lib_path.contains("::") && lib_path != p_target.res_path) {
				String lib_abs = resolve_abs_path(p_ctx, lib_path);
				if (p_ctx.session) {
					p_ctx.session->transaction().record_file_mutation(lib_abs);
					p_ctx.session->transaction().record_resource_cache_touch(lib_path);
				}
				ResourceSaver::save(p_target.library, lib_path);
			}
		}
		if (p_target.animation.is_valid()) {
			String anim_path = p_target.animation->get_path();
			if (!anim_path.is_empty() && !anim_path.contains("::") && anim_path != p_target.res_path) {
				String anim_abs = resolve_abs_path(p_ctx, anim_path);
				if (p_ctx.session) {
					p_ctx.session->transaction().record_file_mutation(anim_abs);
					p_ctx.session->transaction().record_resource_cache_touch(anim_path);
				}
				ResourceSaver::save(p_target.animation, anim_path);
			}
		}

		Ref<PackedScene> packed;
		packed.instantiate();
		Error err = packed->pack(p_target.scene_root);
		if (err != OK) {
			return err;
		}
		err = ResourceSaver::save(packed, p_target.res_path);
		if (err == OK && p_ctx.session && p_target.owned_by_session) {
			p_ctx.session->mark_scene_dirty(p_target.res_path, false);
		}
		return err;
	}

	record_dir_chain(p_ctx, p_target.abs_path.get_base_dir());
	if (p_ctx.session) {
		if (p_target.newly_created_resource) {
			p_ctx.session->transaction().record_file_creation(p_target.abs_path);
		} else {
			p_ctx.session->transaction().record_file_mutation(p_target.abs_path);
		}
		p_ctx.session->transaction().record_resource_cache_touch(p_target.res_path);
	}
	Ref<Resource> to_save = p_target.library.is_valid() ? Ref<Resource>(p_target.library) : Ref<Resource>(p_target.animation);
	Error err = ResourceSaver::save(to_save, p_target.res_path);
	if (err == OK) {
		to_save->set_path(p_target.res_path, true);
	}
	return err;
}

static Dictionary serialize_animation(const Ref<Animation> &p_anim, const String &p_name) {
	Dictionary out;
	out["name"] = p_name;
	out["length"] = p_anim->get_length();
	out["loop_mode"] = loop_mode_to_string(p_anim->get_loop_mode());
	out["step"] = p_anim->get_step();
	out["track_count"] = p_anim->get_track_count();

	Array tracks_arr;
	for (int i = 0; i < p_anim->get_track_count(); i++) {
		Animation::TrackType tt = p_anim->track_get_type(i);
		Dictionary td;
		td["index"] = i;
		td["type"] = track_type_to_string(tt);
		td["path"] = String(p_anim->track_get_path(i));
		td["enabled"] = p_anim->track_is_enabled(i);
		td["interpolation"] = interpolation_to_string(p_anim->track_get_interpolation_type(i));
		td["loop_wrap"] = p_anim->track_get_interpolation_loop_wrap(i);
		if (tt == Animation::TYPE_VALUE) {
			td["update_mode"] = update_mode_to_string(p_anim->value_track_get_update_mode(i));
		} else if (tt == Animation::TYPE_AUDIO) {
			td["use_blend"] = p_anim->audio_track_is_use_blend(i);
		}

		int key_count = p_anim->track_get_key_count(i);
		td["key_count"] = key_count;
		Array keys_arr;
		for (int k = 0; k < key_count; k++) {
			Dictionary kd;
			kd["time"] = p_anim->track_get_key_time(i, k);
			kd["transition"] = p_anim->track_get_key_transition(i, k);

			switch (tt) {
				case Animation::TYPE_VALUE: {
					Variant val = p_anim->track_get_key_value(i, k);
					kd["value"] = ProtocolSchema::to_json_compatible(val);
					kd["value_type"] = Variant::get_type_name(val.get_type());
				} break;
				case Animation::TYPE_POSITION_3D: {
					Vector3 v;
					p_anim->position_track_get_key(i, k, &v);
					kd["value"] = ProtocolSchema::to_json_compatible(v);
				} break;
				case Animation::TYPE_ROTATION_3D: {
					Quaternion q;
					p_anim->rotation_track_get_key(i, k, &q);
					kd["value"] = ProtocolSchema::to_json_compatible(q);
				} break;
				case Animation::TYPE_SCALE_3D: {
					Vector3 v;
					p_anim->scale_track_get_key(i, k, &v);
					kd["value"] = ProtocolSchema::to_json_compatible(v);
				} break;
				case Animation::TYPE_BLEND_SHAPE: {
					float v = 0.0f;
					p_anim->blend_shape_track_get_key(i, k, &v);
					kd["value"] = v;
				} break;
				case Animation::TYPE_BEZIER: {
					kd["value"] = p_anim->bezier_track_get_key_value(i, k);
					kd["in_handle"] = ProtocolSchema::to_json_compatible(p_anim->bezier_track_get_key_in_handle(i, k));
					kd["out_handle"] = ProtocolSchema::to_json_compatible(p_anim->bezier_track_get_key_out_handle(i, k));
				} break;
				case Animation::TYPE_METHOD: {
					kd["method"] = String(p_anim->method_track_get_name(i, k));
					Vector<Variant> params = p_anim->method_track_get_params(i, k);
					Array params_arr;
					for (int p = 0; p < params.size(); p++) {
						params_arr.push_back(ProtocolSchema::to_json_compatible(params[p]));
					}
					kd["args"] = params_arr;
				} break;
				case Animation::TYPE_AUDIO: {
					Ref<Resource> stream = p_anim->audio_track_get_key_stream(i, k);
					kd["stream_path"] = stream.is_valid() ? stream->get_path() : String();
					kd["start_offset"] = p_anim->audio_track_get_key_start_offset(i, k);
					kd["end_offset"] = p_anim->audio_track_get_key_end_offset(i, k);
				} break;
				case Animation::TYPE_ANIMATION: {
					kd["animation"] = String(p_anim->animation_track_get_key_animation(i, k));
				} break;
			}
			keys_arr.push_back(kd);
		}
		td["keyframes"] = keys_arr;
		tracks_arr.push_back(td);
	}
	out["tracks"] = tracks_arr;
	return out;
}

static AuthoringOpResult cmd_anim_create_library(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String res_path_arg = p_args.get("resource_path", p_args.get("path", ""));
	String library_name = p_args.get("library_name", "");
	bool replace = p_args.get("replace", false);

	if (!scene_path.is_empty()) {
		AnimTarget target;
		AuthoringOpResult err_res;
		if (!open_scene_player(p_ctx, p_args, target, err_res)) {
			return err_res;
		}

		StringName lib_sn(library_name);
		if (target.player->has_animation_library(lib_sn)) {
			if (!replace) {
				target.library = target.player->get_animation_library(lib_sn);
				Dictionary out;
				out["scene_path"] = target.res_path;
				out["node_path"] = target.node_path;
				out["library_name"] = library_name;
				out["created"] = false;
				return AuthoringOpResult::success(out);
			}
			target.player->remove_animation_library(lib_sn);
		}

		Ref<AnimationLibrary> lib;
		if (!res_path_arg.is_empty()) {
			String lib_res = resolve_res_path(p_ctx, res_path_arg);
			String lib_abs = resolve_abs_path(p_ctx, res_path_arg);
			if (FileAccess::exists(lib_abs) || ResourceLoader::exists(lib_res)) {
				lib = ResourceLoader::load(lib_res, "AnimationLibrary", ResourceFormatLoader::CACHE_MODE_REPLACE);
			}
			if (lib.is_null()) {
				lib.instantiate();
				if (!p_ctx.dry_run) {
					record_dir_chain(p_ctx, lib_abs.get_base_dir());
					if (p_ctx.session) {
						p_ctx.session->transaction().record_file_creation(lib_abs);
						p_ctx.session->transaction().record_resource_cache_touch(lib_res);
					}
					Error lerr = ResourceSaver::save(lib, lib_res);
					if (lerr != OK) {
						return AuthoringOpResult::failure("SAVE_FAILED", lib_res, vformat("Failed to save AnimationLibrary (err=%d).", (int)lerr));
					}
					lib->set_path(lib_res, true);
				}
			}
		} else {
			lib.instantiate();
		}

		Error add_err = target.player->add_animation_library(lib_sn, lib);
		if (add_err != OK) {
			return AuthoringOpResult::failure("ADD_LIBRARY_FAILED", library_name, vformat("Failed to add AnimationLibrary '%s' (err=%d).", library_name, (int)add_err));
		}

		target.library = lib;
		Error err = save_anim_target(p_ctx, target);
		if (err != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save scene (err=%d).", (int)err));
		}

		Dictionary out;
		out["scene_path"] = target.res_path;
		out["node_path"] = target.node_path;
		out["library_name"] = library_name;
		if (!res_path_arg.is_empty()) {
			out["resource_path"] = resolve_res_path(p_ctx, res_path_arg);
		}
		out["created"] = true;
		return AuthoringOpResult::success(out);
	}

	if (!res_path_arg.is_empty()) {
		String lib_res = resolve_res_path(p_ctx, res_path_arg);
		String lib_abs = resolve_abs_path(p_ctx, res_path_arg);
		Ref<AnimationLibrary> lib;
		lib.instantiate();
		if (!p_ctx.dry_run) {
			record_dir_chain(p_ctx, lib_abs.get_base_dir());
			if (p_ctx.session) {
				p_ctx.session->transaction().record_file_creation(lib_abs);
				p_ctx.session->transaction().record_resource_cache_touch(lib_res);
			}
			Error err = ResourceSaver::save(lib, lib_res);
			if (err != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", lib_res, vformat("Failed to save AnimationLibrary (err=%d).", (int)err));
			}
			lib->set_path(lib_res, true);
		}
		Dictionary out;
		out["resource_path"] = lib_res;
		out["created"] = true;
		return AuthoringOpResult::success(out);
	}

	return AuthoringOpResult::failure("INVALID_ARGS", "anim.create_library", "Specify 'scene_path' (+ 'node_path') or 'resource_path'.");
}

static AuthoringOpResult cmd_anim_create(const Dictionary &p_args, AuthoringContext &p_ctx) {
	bool replace = p_args.get("replace", true);

	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, true, target, err_res)) {
		return err_res;
	}

	if (replace && target.library.is_valid()) {
		StringName anim_sn(target.animation_name);
		if (target.library->has_animation(anim_sn)) {
			target.library->remove_animation(anim_sn);
		}
		target.animation.instantiate();
		target.library->add_animation(anim_sn, target.animation);
	} else if (replace && !target.is_scene) {
		target.animation.instantiate();
	}

	if (p_args.has("length")) {
		double len = (double)p_args["length"];
		if (len < ANIM_MIN_LENGTH) {
			len = ANIM_MIN_LENGTH;
		}
		target.animation->set_length(len);
	}
	if (p_args.has("loop_mode")) {
		Animation::LoopMode lm = Animation::LOOP_NONE;
		if (!parse_loop_mode(p_args["loop_mode"], lm)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "loop_mode", "Expected 'none', 'linear', or 'pingpong'.");
		}
		target.animation->set_loop_mode(lm);
	}
	if (p_args.has("step")) {
		real_t step = (real_t)(double)p_args["step"];
		if (step > 0.0f) {
			target.animation->set_step(step);
		}
	}

	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
	}

	Dictionary out;
	if (target.is_scene) {
		out["scene_path"] = target.res_path;
		out["node_path"] = target.node_path;
		out["library_name"] = target.library_name;
	} else {
		out["resource_path"] = target.res_path;
	}
	out["animation_name"] = target.animation_name;
	out["length"] = target.animation->get_length();
	out["loop_mode"] = loop_mode_to_string(target.animation->get_loop_mode());
	out["step"] = target.animation->get_step();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_add_track(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String type_str = p_args.get("type", "value");
	String path_str = p_args.get("path", p_args.get("track_path", ""));
	if (path_str.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "path", "Missing required track 'path' (e.g. 'Sprite2D:position').");
	}

	Animation::TrackType tt = Animation::TYPE_VALUE;
	if (!parse_track_type(type_str, tt)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "type", vformat("Invalid track type '%s'. Expected one of: value, position_3d, rotation_3d, scale_3d, blend_shape, method, bezier, audio, animation.", type_str));
	}

	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	int at_pos = (int)p_args.get("at_pos", -1);
	int track_idx = target.animation->add_track(tt, at_pos);
	target.animation->track_set_path(track_idx, NodePath(path_str));

	if (p_args.has("update_mode")) {
		Animation::UpdateMode um = Animation::UPDATE_CONTINUOUS;
		if (!parse_update_mode(String(p_args["update_mode"]), um)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "update_mode", "Expected 'continuous', 'discrete', or 'capture'.");
		}
		if (tt == Animation::TYPE_VALUE) {
			target.animation->value_track_set_update_mode(track_idx, um);
		}
	}

	if (p_args.has("interpolation")) {
		Animation::InterpolationType it = Animation::INTERPOLATION_LINEAR;
		if (!parse_interpolation(String(p_args["interpolation"]), it)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "interpolation", "Invalid interpolation type.");
		}
		target.animation->track_set_interpolation_type(track_idx, it);
	}

	if (p_args.has("loop_wrap")) {
		target.animation->track_set_interpolation_loop_wrap(track_idx, (bool)p_args["loop_wrap"]);
	}
	if (p_args.has("enabled")) {
		target.animation->track_set_enabled(track_idx, (bool)p_args["enabled"]);
	}
	if (tt == Animation::TYPE_AUDIO && p_args.has("use_blend")) {
		target.animation->audio_track_set_use_blend(track_idx, (bool)p_args["use_blend"]);
	}

	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
	}

	Dictionary out;
	out["track_index"] = track_idx;
	out["type"] = track_type_to_string(tt);
	out["path"] = String(target.animation->track_get_path(track_idx));
	out["track_count"] = target.animation->get_track_count();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_set_keyframes(const Dictionary &p_args, AuthoringContext &p_ctx) {
	if (!p_args.has("keyframes") || p_args["keyframes"].get_type() != Variant::ARRAY) {
		return AuthoringOpResult::failure("INVALID_ARGS", "keyframes", "Missing required 'keyframes' array.");
	}

	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	Ref<Animation> anim = target.animation;
	int track_idx = -1;
	if (p_args.has("track_index")) {
		track_idx = (int)p_args["track_index"];
	} else if (p_args.has("track_path")) {
		NodePath np = NodePath(String(p_args["track_path"]));
		if (p_args.has("track_type")) {
			Animation::TrackType tt = Animation::TYPE_VALUE;
			if (!parse_track_type(String(p_args["track_type"]), tt)) {
				return AuthoringOpResult::failure("INVALID_ARGS", "track_type", "Invalid 'track_type'.");
			}
			track_idx = anim->find_track(np, tt);
		} else {
			for (int i = 0; i < anim->get_track_count(); i++) {
				if (anim->track_get_path(i) == np) {
					track_idx = i;
					break;
				}
			}
		}
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "track_index", "Specify 'track_index' or 'track_path'.");
	}

	if (track_idx < 0 || track_idx >= anim->get_track_count()) {
		return AuthoringOpResult::failure("TRACK_NOT_FOUND", vformat("%d", track_idx), vformat("Track index %d out of range (track_count=%d).", track_idx, anim->get_track_count()));
	}

	bool clear_existing = p_args.get("clear_existing", false);
	if (clear_existing) {
		for (int k = anim->track_get_key_count(track_idx) - 1; k >= 0; k--) {
			anim->track_remove_key(track_idx, k);
		}
	}

	Animation::TrackType tt = anim->track_get_type(track_idx);

	// Determine expected Variant::Type for TYPE_VALUE tracks (explicit hint OR target node property introspection).
	Variant::Type expected_value_type = Variant::NIL;
	if (p_args.has("value_type")) {
		if (!parse_variant_type_hint(String(p_args["value_type"]), expected_value_type)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "value_type", vformat("Unknown value_type '%s'.", String(p_args["value_type"])));
		}
	} else if (tt == Animation::TYPE_VALUE && target.is_scene && target.player) {
		Node *anim_root = resolve_animation_root(target.player, target.scene_root);
		NodePath tp = anim->track_get_path(track_idx);
		if (anim_root && anim_root->has_node_and_resource(tp)) {
			Ref<Resource> res;
			Vector<StringName> leftover;
			Node *n = anim_root->get_node_and_resource(tp, res, leftover);
			Object *obj = res.is_valid() ? (Object *)res.ptr() : (Object *)n;
			if (obj && !leftover.is_empty()) {
				bool valid = false;
				Variant::Type prop_t = obj->get_static_property_type_indexed(leftover, &valid);
				if (valid && prop_t != Variant::NIL) {
					expected_value_type = prop_t;
				}
			}
		}
	}

	Array keyframes = p_args["keyframes"];
	int inserted = 0;

	for (int i = 0; i < keyframes.size(); i++) {
		if (keyframes[i].get_type() != Variant::DICTIONARY) {
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("keyframes[%d]", i), "Each keyframe must be an object {time, ...}.");
		}
		Dictionary kd = keyframes[i];
		if (!kd.has("time")) {
			return AuthoringOpResult::failure("INVALID_ARGS", vformat("keyframes[%d].time", i), "Keyframe missing required 'time'.");
		}
		double time = (double)kd["time"];
		real_t transition = kd.has("transition") ? (real_t)(double)kd["transition"] : 1.0f;

		switch (tt) {
			case Animation::TYPE_VALUE: {
				Variant::Type key_type = expected_value_type;
				if (kd.has("value_type")) {
					if (!parse_variant_type_hint(String(kd["value_type"]), key_type)) {
						return AuthoringOpResult::failure("INVALID_ARGS", vformat("keyframes[%d].value_type", i), "Invalid value_type.");
					}
				}
				Variant converted;
				String conv_err;
				if (!convert_json_value_for_track(kd.get("value", Variant()), key_type, converted, conv_err)) {
					return AuthoringOpResult::failure("INVALID_KEYFRAME_VALUE", vformat("keyframes[%d].value", i), conv_err);
				}
				anim->track_insert_key(track_idx, time, converted, transition);
			} break;
			case Animation::TYPE_POSITION_3D: {
				Vector3 v;
				if (!parse_vec3(kd.get("value", Variant()), v)) {
					return AuthoringOpResult::failure("INVALID_KEYFRAME_VALUE", vformat("keyframes[%d].value", i), "position_3d keyframe value must be [x, y, z].");
				}
				int kidx = anim->position_track_insert_key(track_idx, time, v);
				anim->track_set_key_transition(track_idx, kidx, transition);
			} break;
			case Animation::TYPE_ROTATION_3D: {
				Quaternion q;
				if (!parse_quat(kd.get("value", Variant()), q)) {
					return AuthoringOpResult::failure("INVALID_KEYFRAME_VALUE", vformat("keyframes[%d].value", i), "rotation_3d keyframe value must be quaternion [x, y, z, w] or {euler_deg:[rx,ry,rz]}.");
				}
				int kidx = anim->rotation_track_insert_key(track_idx, time, q);
				anim->track_set_key_transition(track_idx, kidx, transition);
			} break;
			case Animation::TYPE_SCALE_3D: {
				Vector3 v;
				if (!parse_vec3(kd.get("value", Variant()), v)) {
					return AuthoringOpResult::failure("INVALID_KEYFRAME_VALUE", vformat("keyframes[%d].value", i), "scale_3d keyframe value must be [x, y, z].");
				}
				int kidx = anim->scale_track_insert_key(track_idx, time, v);
				anim->track_set_key_transition(track_idx, kidx, transition);
			} break;
			case Animation::TYPE_BLEND_SHAPE: {
				float v = (float)(double)kd.get("value", 0.0);
				int kidx = anim->blend_shape_track_insert_key(track_idx, time, v);
				anim->track_set_key_transition(track_idx, kidx, transition);
			} break;
			case Animation::TYPE_BEZIER: {
				real_t val = (real_t)(double)kd.get("value", 0.0);
				Vector2 in_h(0, 0), out_h(0, 0);
				if (kd.has("in_handle")) {
					parse_vec2(kd["in_handle"], in_h);
				}
				if (kd.has("out_handle")) {
					parse_vec2(kd["out_handle"], out_h);
				}
				anim->bezier_track_insert_key(track_idx, time, val, in_h, out_h);
			} break;
			case Animation::TYPE_METHOD: {
				String method = kd.get("method", kd.get("value", ""));
				if (method.is_empty()) {
					return AuthoringOpResult::failure("INVALID_KEYFRAME_VALUE", vformat("keyframes[%d].method", i), "Method keyframe requires 'method' string.");
				}
				Dictionary md;
				md["method"] = method;
				md["args"] = kd.has("args") && kd["args"].get_type() == Variant::ARRAY ? Array(kd["args"]) : Array();
				anim->track_insert_key(track_idx, time, md, transition);
			} break;
			case Animation::TYPE_AUDIO: {
				String stream_path = kd.get("stream_path", kd.get("value", ""));
				Ref<Resource> stream;
				if (!stream_path.is_empty()) {
					String s_res = resolve_res_path(p_ctx, stream_path);
					stream = ResourceLoader::load(s_res);
					if (stream.is_null()) {
						return AuthoringOpResult::failure("RESOURCE_NOT_FOUND", stream_path, vformat("Failed to load AudioStream: %s", stream_path));
					}
				}
				real_t start_off = (real_t)(double)kd.get("start_offset", 0.0);
				real_t end_off = (real_t)(double)kd.get("end_offset", 0.0);
				anim->audio_track_insert_key(track_idx, time, stream, start_off, end_off);
			} break;
			case Animation::TYPE_ANIMATION: {
				String sub_anim = kd.get("animation", kd.get("value", ""));
				anim->animation_track_insert_key(track_idx, time, StringName(sub_anim));
			} break;
		}
		inserted++;
	}

	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
	}

	Dictionary out;
	out["track_index"] = track_idx;
	out["inserted_count"] = inserted;
	out["key_count"] = anim->track_get_key_count(track_idx);
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_bake_linear(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	Ref<Animation> animation = target.animation;
	float fps = MAX(1.0f, (float)(double)p_args.get("fps", 30.0));
	bool b_trs = p_args.get("bake_trs", true);
	bool b_bs = p_args.get("bake_blend_shape", true);
	bool b_v = p_args.get("bake_value", true);

	// Exact rescued algorithm from AnimationTrackEditor::_edit_menu_pressed(EDIT_BAKE_ANIMATION_CONFIRM).
	double anim_len = animation->get_length() + CMP_EPSILON;
	double dur_step = 1.0 / (double)fps;
	int baked_tracks = 0;
	int total_keys_inserted = 0;

	for (int i = 0; i < animation->get_track_count(); i++) {
		Animation::TrackType type = animation->track_get_type(i);
		bool do_bake = false;
		do_bake |= b_trs && (type == Animation::TYPE_POSITION_3D || type == Animation::TYPE_ROTATION_3D || type == Animation::TYPE_SCALE_3D);
		do_bake |= b_bs && type == Animation::TYPE_BLEND_SHAPE;
		do_bake |= b_v && type == Animation::TYPE_VALUE;

		if (!do_bake || animation->track_is_compressed(i) || animation->track_get_key_count(i) == 0) {
			continue;
		}

		Animation::InterpolationType it = animation->track_get_interpolation_type(i);
		if (it == Animation::INTERPOLATION_NEAREST) {
			continue;
		}

		bool is_using_angle = (it == Animation::INTERPOLATION_LINEAR_ANGLE || it == Animation::INTERPOLATION_CUBIC_ANGLE || it == Animation::INTERPOLATION_MAKIMA_ANGLE);
		Vector<Pair<double, Variant>> insert_queue;

		switch (type) {
			case Animation::TYPE_POSITION_3D: {
				for (double delta_t = 0.0; delta_t <= anim_len; delta_t += dur_step) {
					Vector3 v;
					animation->try_position_track_interpolate(i, delta_t, &v);
					insert_queue.push_back(Pair<double, Variant>(delta_t, v));
				}
			} break;
			case Animation::TYPE_ROTATION_3D: {
				for (double delta_t = 0.0; delta_t <= anim_len; delta_t += dur_step) {
					Quaternion q;
					animation->try_rotation_track_interpolate(i, delta_t, &q);
					insert_queue.push_back(Pair<double, Variant>(delta_t, q));
				}
			} break;
			case Animation::TYPE_SCALE_3D: {
				for (double delta_t = 0.0; delta_t <= anim_len; delta_t += dur_step) {
					Vector3 v;
					animation->try_scale_track_interpolate(i, delta_t, &v);
					insert_queue.push_back(Pair<double, Variant>(delta_t, v));
				}
			} break;
			case Animation::TYPE_BLEND_SHAPE: {
				for (double delta_t = 0.0; delta_t <= anim_len; delta_t += dur_step) {
					float v = 0.0f;
					animation->try_blend_shape_track_interpolate(i, delta_t, &v);
					insert_queue.push_back(Pair<double, Variant>(delta_t, v));
				}
			} break;
			case Animation::TYPE_VALUE: {
				for (double delta_t = 0.0; delta_t <= anim_len; delta_t += dur_step) {
					insert_queue.push_back(Pair<double, Variant>(delta_t, animation->value_track_interpolate(i, delta_t)));
				}
			} break;
			default:
				break;
		}

		for (int j = animation->track_get_key_count(i) - 1; j >= 0; j--) {
			animation->track_remove_key(i, j);
		}
		animation->track_set_interpolation_type(i, is_using_angle ? Animation::INTERPOLATION_LINEAR_ANGLE : Animation::INTERPOLATION_LINEAR);
		for (int j = 0; j < insert_queue.size(); j++) {
			animation->track_insert_key(i, insert_queue[j].first, insert_queue[j].second);
			total_keys_inserted++;
		}
		baked_tracks++;
	}

	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
	}

	Dictionary out;
	out["animation_name"] = target.animation_name;
	out["fps"] = fps;
	out["baked_tracks_count"] = baked_tracks;
	out["total_keys_inserted"] = total_keys_inserted;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_optimize(const Dictionary &p_args, AuthoringContext &p_ctx) {
	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	Ref<Animation> anim = target.animation;
	real_t velocity_err = (real_t)(double)p_args.get("allowed_velocity_err", 0.01);
	real_t angular_err = (real_t)(double)p_args.get("allowed_angular_err", 0.01);
	int precision = (int)p_args.get("precision", 3);

	int keys_before = 0;
	for (int i = 0; i < anim->get_track_count(); i++) {
		keys_before += anim->track_get_key_count(i);
	}

	anim->optimize(velocity_err, angular_err, precision);

	int keys_after = 0;
	for (int i = 0; i < anim->get_track_count(); i++) {
		keys_after += anim->track_get_key_count(i);
	}

	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
	}

	Dictionary out;
	out["animation_name"] = target.animation_name;
	out["keys_before"] = keys_before;
	out["keys_after"] = keys_after;
	out["removed_keys"] = MAX(0, keys_before - keys_after);
	return AuthoringOpResult::success(out);
}

static void cleanup_single_animation(Ref<Animation> p_animation, Node *p_root, bool p_remove_tracks, bool p_remove_keys, bool p_trim_head, bool p_trim_end, int &r_removed_tracks, int &r_removed_keys) {
	// Exact rescued algorithm from AnimationTrackEditor::_cleanup_animation.
	for (int i = 0; i < p_animation->get_track_count(); i++) {
		bool prop_exists = false;
		Variant::Type valid_type = Variant::NIL;
		Object *obj = nullptr;

		if (p_root) {
			NodePath tp = p_animation->track_get_path(i);
			if (p_root->has_node_and_resource(tp)) {
				Ref<Resource> res;
				Vector<StringName> leftover_path;
				Node *node = p_root->get_node_and_resource(tp, res, leftover_path);
				if (res.is_valid()) {
					obj = res.ptr();
				} else if (node) {
					obj = node;
				}
				if (obj && p_animation->track_get_type(i) == Animation::TYPE_VALUE) {
					valid_type = obj->get_static_property_type_indexed(leftover_path, &prop_exists);
				}
			}

			if (!obj && p_remove_tracks) {
				r_removed_keys += p_animation->track_get_key_count(i);
				p_animation->remove_track(i);
				r_removed_tracks++;
				i--;
				continue;
			}
		}

		if (p_trim_head) {
			if (p_animation->track_get_type(i) == Animation::TYPE_AUDIO && p_animation->track_find_key(i, 0.0, Animation::FIND_MODE_EXACT) < 0) {
				for (int j = 0; j < p_animation->track_get_key_count(i); j++) {
					double t = p_animation->track_get_key_time(i, j);
					if (t < 0.0) {
						if (j == p_animation->track_get_key_count(i) - 1 || (j + 1 < p_animation->track_get_key_count(i) && p_animation->track_get_key_time(i, j + 1) > 0.0)) {
							Ref<AudioStream> stream = p_animation->audio_track_get_key_stream(i, j);
							if (stream.is_null()) {
								p_animation->track_remove_key(i, j);
								r_removed_keys++;
								j--;
								continue;
							}
							double len = stream->get_length() - p_animation->audio_track_get_key_end_offset(i, j);
							double prev_offset = p_animation->audio_track_get_key_start_offset(i, j);
							double diff = prev_offset - t;
							if (diff >= len) {
								p_animation->track_remove_key(i, j);
								r_removed_keys++;
								j--;
								continue;
							}
							p_animation->audio_track_set_key_start_offset(i, j, (real_t)diff);
							p_animation->track_set_key_time(i, j, 0.0);
						} else {
							p_animation->track_remove_key(i, j);
							r_removed_keys++;
							j--;
						}
					}
				}
			} else {
				for (int j = 0; j < p_animation->track_get_key_count(i); j++) {
					if (p_animation->track_get_key_time(i, j) < 0.0) {
						p_animation->track_remove_key(i, j);
						r_removed_keys++;
						j--;
					}
				}
			}
		}

		if (p_trim_end) {
			double anim_len = p_animation->get_length();
			if (p_animation->track_get_type(i) == Animation::TYPE_AUDIO) {
				for (int j = 0; j < p_animation->track_get_key_count(i); j++) {
					double t = p_animation->track_get_key_time(i, j);
					if (t <= anim_len && (j == p_animation->track_get_key_count(i) - 1 || (j + 1 < p_animation->track_get_key_count(i) && p_animation->track_get_key_time(i, j + 1) > anim_len))) {
						Ref<AudioStream> stream = p_animation->audio_track_get_key_stream(i, j);
						if (stream.is_null()) {
							continue;
						}
						double len = stream->get_length() - p_animation->audio_track_get_key_start_offset(i, j);
						if (t + len < anim_len) {
							continue;
						}
						double diff = t + len - anim_len;
						if (diff >= len) {
							p_animation->track_remove_key(i, j);
							r_removed_keys++;
							j--;
							continue;
						}
						p_animation->audio_track_set_key_end_offset(i, j, (real_t)diff);
					} else if (t > anim_len) {
						p_animation->track_remove_key(i, j);
						r_removed_keys++;
						j--;
					}
				}
			} else {
				for (int j = 0; j < p_animation->track_get_key_count(i); j++) {
					if (p_animation->track_get_key_time(i, j) > anim_len) {
						p_animation->track_remove_key(i, j);
						r_removed_keys++;
						j--;
					}
				}
			}
		}

		if (prop_exists && p_animation->track_get_type(i) == Animation::TYPE_VALUE && p_remove_keys) {
			for (int j = 0; j < p_animation->track_get_key_count(i); j++) {
				Variant v = p_animation->track_get_key_value(i, j);
				if (!Variant::can_convert(v.get_type(), valid_type)) {
					p_animation->track_remove_key(i, j);
					r_removed_keys++;
					j--;
				}
			}
		}

		if (p_animation->track_get_key_count(i) == 0 && p_remove_tracks) {
			p_animation->remove_track(i);
			r_removed_tracks++;
			i--;
		}
	}
}

static AuthoringOpResult cmd_anim_cleanup(const Dictionary &p_args, AuthoringContext &p_ctx) {
	bool cleanup_all = p_args.get("cleanup_all", false);
	bool remove_tracks = p_args.get("remove_invalid_tracks", true);
	bool remove_keys = p_args.get("remove_invalid_keys", true);
	bool trim_head = p_args.get("trim_head", false);
	bool trim_end = p_args.get("trim_end", false);

	int removed_tracks = 0;
	int removed_keys = 0;
	int cleaned_anims = 0;

	if (cleanup_all && !String(p_args.get("scene_path", "")).is_empty()) {
		AnimTarget target;
		AuthoringOpResult err_res;
		if (!open_scene_player(p_ctx, p_args, target, err_res)) {
			return err_res;
		}
		Node *anim_root = resolve_animation_root(target.player, target.scene_root);
		for (const StringName &aname : target.player->get_sorted_animation_list()) {
			Ref<Animation> a = target.player->get_animation(aname);
			if (a.is_valid()) {
				cleanup_single_animation(a, anim_root, remove_tracks, remove_keys, trim_head, trim_end, removed_tracks, removed_keys);
				cleaned_anims++;
			}
		}
		Error err = save_anim_target(p_ctx, target);
		if (err != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save scene (err=%d).", (int)err));
		}
	} else {
		AnimTarget target;
		AuthoringOpResult err_res;
		if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
			return err_res;
		}
		Node *anim_root = target.is_scene ? resolve_animation_root(target.player, target.scene_root) : nullptr;
		cleanup_single_animation(target.animation, anim_root, remove_tracks, remove_keys, trim_head, trim_end, removed_tracks, removed_keys);
		cleaned_anims = 1;
		Error err = save_anim_target(p_ctx, target);
		if (err != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save animation target (err=%d).", (int)err));
		}
	}

	Dictionary out;
	out["cleaned_animations"] = cleaned_anims;
	out["removed_tracks"] = removed_tracks;
	out["removed_keys"] = removed_keys;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_create_reset(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "anim.create_reset", "Missing required 'scene_path' containing an AnimationPlayer.");
	}

	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_scene_player(p_ctx, p_args, target, err_res)) {
		return err_res;
	}

	AnimationPlayer *player = target.player;
	Node *anim_root = resolve_animation_root(player, target.scene_root);
	bool use_current_node_values = p_args.get("use_current_node_values", true);

	// Ensure default "" library & RESET animation exist (exact logic from AnimationTrackEditor::_create_and_get_reset_animation).
	Ref<AnimationLibrary> default_lib;
	if (player->has_animation_library("")) {
		default_lib = player->get_animation_library("");
	} else {
		default_lib.instantiate();
		player->add_animation_library("", default_lib);
	}

	StringName reset_sn("RESET");
	Ref<Animation> reset_anim;
	if (default_lib->has_animation(reset_sn)) {
		reset_anim = default_lib->get_animation(reset_sn);
	} else {
		reset_anim.instantiate();
		reset_anim->set_length(ANIM_MIN_LENGTH);
		default_lib->add_animation(reset_sn, reset_anim);
	}

	Vector<Ref<Animation>> source_anims;
	String specific_anim = p_args.get("animation_name", "");
	if (!specific_anim.is_empty()) {
		String lib_name, anim_name;
		split_lib_and_anim(p_args, lib_name, anim_name);
		String full_name = lib_name.is_empty() ? anim_name : (lib_name + "/" + anim_name);
		if (!player->has_animation(StringName(full_name))) {
			return AuthoringOpResult::failure("ANIMATION_NOT_FOUND", full_name, vformat("Animation '%s' not found on AnimationPlayer.", full_name));
		}
		source_anims.push_back(player->get_animation(StringName(full_name)));
	} else {
		for (const StringName &aname : player->get_sorted_animation_list()) {
			if (aname == reset_sn) {
				continue;
			}
			Ref<Animation> a = player->get_animation(aname);
			if (a.is_valid()) {
				source_anims.push_back(a);
			}
		}
	}

	int tracks_added = 0;
	int tracks_updated = 0;

	for (const Ref<Animation> &src_anim : source_anims) {
		for (int t = 0; t < src_anim->get_track_count(); t++) {
			Animation::TrackType tt = src_anim->track_get_type(t);
			if (tt == Animation::TYPE_ANIMATION || tt == Animation::TYPE_AUDIO || tt == Animation::TYPE_METHOD) {
				continue;
			}

			NodePath path = src_anim->track_get_path(t);
			int dst_track = reset_anim->find_track(path, tt);
			if (dst_track == -1) {
				dst_track = reset_anim->add_track(tt);
				reset_anim->track_set_path(dst_track, path);
				tracks_added++;
			} else {
				tracks_updated++;
			}

			if (tt == Animation::TYPE_VALUE) {
				reset_anim->value_track_set_update_mode(dst_track, src_anim->value_track_get_update_mode(t));
			}
			reset_anim->track_set_interpolation_type(dst_track, src_anim->track_get_interpolation_type(t));
			reset_anim->track_set_interpolation_loop_wrap(dst_track, src_anim->track_get_interpolation_loop_wrap(t));

			// Determine RESET key value at time 0.0 (live scene value if available, otherwise track key 0).
			Variant reset_val;
			bool got_val = false;
			if (use_current_node_values && anim_root && anim_root->has_node_and_resource(path)) {
				Ref<Resource> res;
				Vector<StringName> leftover;
				Node *n = anim_root->get_node_and_resource(path, res, leftover);
				Object *obj = res.is_valid() ? (Object *)res.ptr() : (Object *)n;
				if (tt == Animation::TYPE_VALUE && obj && !leftover.is_empty()) {
					bool valid = false;
					reset_val = obj->get_indexed(leftover, &valid);
					got_val = valid;
				} else if (tt == Animation::TYPE_BEZIER && obj && !leftover.is_empty()) {
					bool valid = false;
					Variant v = obj->get_indexed(leftover, &valid);
					if (valid) {
						reset_val = (real_t)(double)v;
						got_val = true;
					}
				} else if (Node3D *n3d = Object::cast_to<Node3D>(n)) {
					if (tt == Animation::TYPE_POSITION_3D) {
						reset_val = n3d->get_position();
						got_val = true;
					} else if (tt == Animation::TYPE_ROTATION_3D) {
						reset_val = n3d->get_quaternion();
						got_val = true;
					} else if (tt == Animation::TYPE_SCALE_3D) {
						reset_val = n3d->get_scale();
						got_val = true;
					} else if (tt == Animation::TYPE_BLEND_SHAPE) {
						if (MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(n)) {
							if (path.get_subname_count() > 0) {
								int bs_idx = mi->find_blend_shape_by_name(path.get_subname(0));
								if (bs_idx >= 0) {
									reset_val = mi->get_blend_shape_value(bs_idx);
									got_val = true;
								}
							}
						}
					}
				}
			}

			if (!got_val && src_anim->track_get_key_count(t) > 0) {
				if (tt == Animation::TYPE_BEZIER) {
					reset_val = src_anim->bezier_track_get_key_value(t, 0);
					got_val = true;
				} else {
					reset_val = src_anim->track_get_key_value(t, 0);
					got_val = true;
				}
			}

			if (!got_val) {
				continue;
			}

			int existing_idx = reset_anim->track_find_key(dst_track, 0.0, Animation::FIND_MODE_APPROX);
			if (existing_idx >= 0) {
				reset_anim->track_remove_key(dst_track, existing_idx);
			}

			if (tt == Animation::TYPE_BEZIER) {
				reset_anim->bezier_track_insert_key(dst_track, 0.0, (real_t)(double)reset_val, Vector2(), Vector2());
			} else if (tt == Animation::TYPE_POSITION_3D) {
				reset_anim->position_track_insert_key(dst_track, 0.0, reset_val);
			} else if (tt == Animation::TYPE_ROTATION_3D) {
				reset_anim->rotation_track_insert_key(dst_track, 0.0, reset_val);
			} else if (tt == Animation::TYPE_SCALE_3D) {
				reset_anim->scale_track_insert_key(dst_track, 0.0, reset_val);
			} else if (tt == Animation::TYPE_BLEND_SHAPE) {
				reset_anim->blend_shape_track_insert_key(dst_track, 0.0, (float)(double)reset_val);
			} else {
				reset_anim->track_insert_key(dst_track, 0.0, reset_val, 1.0f);
			}
		}
	}

	target.library = default_lib;
	target.animation = reset_anim;
	Error err = save_anim_target(p_ctx, target);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", target.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = target.res_path;
	out["node_path"] = target.node_path;
	out["animation_name"] = "RESET";
	out["tracks_added"] = tracks_added;
	out["tracks_updated"] = tracks_updated;
	out["total_tracks"] = reset_anim->get_track_count();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_anim_inspect(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String anim_name_arg = p_args.get("animation_name", p_args.get("name", ""));

	// If scene_path is given without animation_name, inspect all libraries & animations on the AnimationPlayer.
	if (!scene_path.is_empty() && anim_name_arg.is_empty()) {
		AnimTarget target;
		AuthoringOpResult err_res;
		if (!open_scene_player(p_ctx, p_args, target, err_res)) {
			return err_res;
		}
		Dictionary libs_out;
		LocalVector<StringName> lib_list;
		target.player->get_animation_library_list(&lib_list);
		for (const StringName &lib_sn : lib_list) {
			Ref<AnimationLibrary> lib = target.player->get_animation_library(lib_sn);
			if (lib.is_null()) {
				continue;
			}
			Dictionary anims_dict;
			LocalVector<StringName> anim_list;
			lib->get_animation_list(&anim_list);
			for (const StringName &a_sn : anim_list) {
				Ref<Animation> a = lib->get_animation(a_sn);
				if (a.is_valid()) {
					anims_dict[String(a_sn)] = serialize_animation(a, String(a_sn));
				}
			}
			libs_out[String(lib_sn)] = anims_dict;
		}

		Dictionary out;
		out["scene_path"] = target.res_path;
		out["node_path"] = target.node_path;
		out["libraries"] = libs_out;
		return AuthoringOpResult::success(out);
	}

	AnimTarget target;
	AuthoringOpResult err_res;
	if (!open_animation_target(p_ctx, p_args, false, target, err_res)) {
		return err_res;
	}

	Dictionary out = serialize_animation(target.animation, target.animation_name);
	if (target.is_scene) {
		out["scene_path"] = target.res_path;
		out["node_path"] = target.node_path;
		out["library_name"] = target.library_name;
	} else {
		out["resource_path"] = target.res_path;
	}
	return AuthoringOpResult::success(out);
}

} // namespace AnimationServiceInternal

Vector<AuthoringCommandSpec> AnimationService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	Array track_types;
	track_types.push_back("value");
	track_types.push_back("position_3d");
	track_types.push_back("rotation_3d");
	track_types.push_back("scale_3d");
	track_types.push_back("blend_shape");
	track_types.push_back("method");
	track_types.push_back("bezier");
	track_types.push_back("audio");
	track_types.push_back("animation");

	Array loop_modes;
	loop_modes.push_back("none");
	loop_modes.push_back("linear");
	loop_modes.push_back("pingpong");

	Array update_modes;
	update_modes.push_back("continuous");
	update_modes.push_back("discrete");
	update_modes.push_back("capture");

	Array interp_modes;
	interp_modes.push_back("nearest");
	interp_modes.push_back("linear");
	interp_modes.push_back("cubic");
	interp_modes.push_back("linear_angle");
	interp_modes.push_back("cubic_angle");
	interp_modes.push_back("makima");
	interp_modes.push_back("makima_angle");

	// 1. anim.create_library
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.create_library";
		s.summary = "Create or attach an AnimationLibrary on an AnimationPlayer in a .tscn or as a standalone .tres.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing an AnimationPlayer.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name on AnimationPlayer (default '' for default library).");
		props["resource_path"] = string_prop("Optional standalone res:// path to save/load the AnimationLibrary .tres.");
		props["replace"] = boolean_prop("Replace an existing library of the same name (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 2. anim.create
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.create";
		s.summary = "Create or update an Animation in an AnimationPlayer library or standalone .tres with length, loop_mode, and step.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing an AnimationPlayer.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name (or 'lib/anim').");
		props["resource_path"] = string_prop("Standalone res:// path to an Animation .tres (alternative to scene_path).");
		props["length"] = number_prop("Animation length in seconds (default 1.0).");
		props["loop_mode"] = string_prop("Loop mode: none, linear, or pingpong.", loop_modes);
		props["step"] = number_prop("Timeline step in seconds (default 1/30).");
		props["replace"] = boolean_prop("Overwrite existing animation if present (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 3. anim.add_track
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.add_track";
		s.summary = "Add a typed track (value, 3D TRS, blend_shape, method, bezier, audio, animation) to an Animation.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name.");
		props["resource_path"] = string_prop("Standalone Animation .tres path.");
		props["type"] = string_prop("Track type.", track_types);
		props["path"] = string_prop("Target NodePath (e.g. 'Sprite2D:position' or 'MeshInstance3D').");
		props["update_mode"] = string_prop("Value track update mode.", update_modes);
		props["interpolation"] = string_prop("Interpolation mode.", interp_modes);
		props["loop_wrap"] = boolean_prop("Enable loop wrap interpolation (default true).");
		props["enabled"] = boolean_prop("Enable track (default true).");
		props["at_pos"] = integer_prop("Optional track insertion index (-1 appends).");
		props["use_blend"] = boolean_prop("Enable audio track blending (audio tracks only).");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 4. anim.set_keyframes
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.set_keyframes";
		s.summary = "Insert declarative keyframes on an Animation track with automatic typed Variant conversion from JSON.";
		s.mutates_project = true;
		Dictionary kf_props;
		kf_props["time"] = number_prop("Keyframe timestamp in seconds.");
		kf_props["value"] = any_prop("Keyframe value (scalar, [x,y], [x,y,z], [x,y,z,w], color, or {$type, value}).");
		kf_props["transition"] = number_prop("Easing transition curve (default 1.0).");
		kf_props["in_handle"] = array_prop(number_prop(), "Bezier in-handle [dx, dy].");
		kf_props["out_handle"] = array_prop(number_prop(), "Bezier out-handle [dx, dy].");
		kf_props["method"] = string_prop("Method name for method tracks.");
		kf_props["args"] = array_prop(any_prop(), "Arguments array for method tracks.");
		kf_props["stream_path"] = string_prop("AudioStream res:// path for audio tracks.");
		kf_props["start_offset"] = number_prop("Audio start offset in seconds.");
		kf_props["end_offset"] = number_prop("Audio end offset in seconds.");
		kf_props["animation"] = string_prop("Sub-animation name for animation tracks.");
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name.");
		props["resource_path"] = string_prop("Standalone Animation .tres path.");
		props["track_index"] = integer_prop("Zero-based track index.");
		props["track_path"] = string_prop("Track NodePath (alternative to track_index).");
		props["track_type"] = string_prop("Optional track type disambiguator when using track_path.", track_types);
		props["value_type"] = string_prop("Optional explicit Variant type hint (Vector2, Vector3, Quaternion, Color, float, int, bool, etc.).");
		props["clear_existing"] = boolean_prop("Clear existing keyframes on this track before inserting (default false).");
		props["keyframes"] = array_prop(object(kf_props, req("time")), "Array of declarative keyframes.");
		s.args_schema = object(props, req("keyframes"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 5. anim.bake_linear
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.bake_linear";
		s.summary = "Bake TRS, blend-shape, and value tracks into sampled linear keyframes at a fixed FPS.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name.");
		props["resource_path"] = string_prop("Standalone Animation .tres path.");
		props["fps"] = number_prop("Sampling rate in frames per second (default 30.0).");
		props["bake_trs"] = boolean_prop("Bake position/rotation/scale 3D tracks (default true).");
		props["bake_blend_shape"] = boolean_prop("Bake blend shape tracks (default true).");
		props["bake_value"] = boolean_prop("Bake value tracks (default true).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 6. anim.optimize
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.optimize";
		s.summary = "Optimize an Animation by pruning redundant keyframes within velocity/angular error tolerances.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name.");
		props["resource_path"] = string_prop("Standalone Animation .tres path.");
		props["allowed_velocity_err"] = number_prop("Allowed linear velocity error (default 0.01).");
		props["allowed_angular_err"] = number_prop("Allowed angular error (default 0.01).");
		props["precision"] = integer_prop("Precision factor (default 3).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 7. anim.cleanup
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.cleanup";
		s.summary = "Clean up broken tracks, incompatible key types, empty tracks, and out-of-range keys.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name (omit if cleanup_all is true).");
		props["resource_path"] = string_prop("Standalone Animation .tres path.");
		props["cleanup_all"] = boolean_prop("Clean all animations on the AnimationPlayer (default false).");
		props["remove_invalid_tracks"] = boolean_prop("Remove missing-target and empty tracks (default true).");
		props["remove_invalid_keys"] = boolean_prop("Remove keys whose Variant type does not match target property (default true).");
		props["trim_head"] = boolean_prop("Trim keys before t=0 (default false).");
		props["trim_end"] = boolean_prop("Trim keys after animation length (default false).");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	// 8. anim.create_reset
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.create_reset";
		s.summary = "Synthesize or update the RESET animation on an AnimationPlayer from animated tracks and scene rest values.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene containing an AnimationPlayer.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Optional source animation library name.");
		props["animation_name"] = string_prop("Optional source animation name (omit to synthesize RESET across all animations).");
		props["use_current_node_values"] = boolean_prop("Sample current scene node values for RESET keys before falling back to key 0 (default true).");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 9. anim.inspect
	{
		AuthoringCommandSpec s;
		s.cmd = "anim.inspect";
		s.summary = "Inspect an Animation (or all libraries on an AnimationPlayer) returning all tracks and keyframes as legible JSON.";
		s.mutates_project = false;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to .tscn scene.");
		props["node_path"] = string_prop("Node path to the AnimationPlayer (default '.').");
		props["library_name"] = string_prop("Library name (default '').");
		props["animation_name"] = string_prop("Animation name (omit with scene_path to inspect all libraries/animations).");
		props["resource_path"] = string_prop("Standalone Animation or AnimationLibrary .tres path.");
		s.args_schema = object(props);
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult AnimationService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace AnimationServiceInternal;

	if (p_cmd == "anim.create_library") {
		return cmd_anim_create_library(p_args, p_ctx);
	} else if (p_cmd == "anim.create") {
		return cmd_anim_create(p_args, p_ctx);
	} else if (p_cmd == "anim.add_track") {
		return cmd_anim_add_track(p_args, p_ctx);
	} else if (p_cmd == "anim.set_keyframes") {
		return cmd_anim_set_keyframes(p_args, p_ctx);
	} else if (p_cmd == "anim.bake_linear") {
		return cmd_anim_bake_linear(p_args, p_ctx);
	} else if (p_cmd == "anim.optimize") {
		return cmd_anim_optimize(p_args, p_ctx);
	} else if (p_cmd == "anim.cleanup") {
		return cmd_anim_cleanup(p_args, p_ctx);
	} else if (p_cmd == "anim.create_reset") {
		return cmd_anim_create_reset(p_args, p_ctx);
	} else if (p_cmd == "anim.inspect") {
		return cmd_anim_inspect(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("AnimationService does not handle command '%s'.", p_cmd));
}

void register_animation_service() {
	AuthoringServiceRegistry::register_service(memnew(AnimationService));
}
