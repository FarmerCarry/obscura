/**************************************************************************/
/*  agent_doc_generator.cpp                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "agent_doc_generator.h"

#include "authoring/core/authoring_service.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/config/engine.h"
#include "core/doc_data.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/version.h"

namespace {

static Error write_text_file(const String &p_path, const String &p_content) {
	String parent = p_path.get_base_dir();
	if (!parent.is_empty() && !DirAccess::dir_exists_absolute(parent)) {
		Error mk_err = DirAccess::make_dir_recursive_absolute(parent);
		if (mk_err != OK) {
			return mk_err;
		}
	}
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	if (f.is_null()) {
		return FileAccess::get_open_error();
	}
	f->store_string(p_content);
	f->close();
	return OK;
}

static String md_escape(const String &p_s) {
	String out = p_s;
	out = out.replace("|", "\\|");
	out = out.replace("\r\n", " ");
	out = out.replace("\n", " ");
	return out.strip_edges();
}

static Variant sample_value_for_arg(const String &p_name, const Dictionary &p_schema) {
	if (p_schema.has("enum")) {
		Array en = p_schema["enum"];
		if (!en.is_empty()) {
			return en[0];
		}
	}
	String t = p_schema.get("type", "any");
	String low = p_name.to_lower();

	if (t == "string") {
		if (low == "scene_path" || low == "main_scene") {
			return "res://scenes/main.tscn";
		}
		if (low == "tileset_path") {
			return "res://assets/tileset.tres";
		}
		if (low == "texture_path") {
			return "res://assets/sprite.png";
		}
		if (low == "mesh_library_path") {
			return "res://assets/blocks.meshlib";
		}
		if (low == "output_path" || low == "output_mesh_path" || low == "output_shape_path" || low == "output_texture_path" || low == "resource_path") {
			return "res://assets/output.tres";
		}
		if (low == "output_dir") {
			return "./captures";
		}
		if (low == "path" || low == "from" || low == "src_path") {
			return "res://scenes/main.tscn";
		}
		if (low == "to") {
			return "res://scenes/moved.tscn";
		}
		if (low == "new_name") {
			return "renamed.png";
		}
		if (low == "node_path" || low == "surface_node_path") {
			return "NodeName";
		}
		if (low == "class_name" || low == "root_class" || low == "root_type" || low == "class") {
			return "Node3D";
		}
		if (low == "action") {
			return "move_right";
		}
		if (low == "preset") {
			return "Windows Desktop";
		}
		if (low == "animation_name") {
			return "idle";
		}
		if (low == "name") {
			return "Example";
		}
		if (low == "message") {
			return "ping";
		}
		if (low == "key") {
			return "application/config/name";
		}
		if (low == "uid") {
			return "uid://example";
		}
		if (low == "language") {
			return "gdscript";
		}
		return "value";
	}
	if (t == "integer") {
		if (low == "ticks") {
			return int64_t(60);
		}
		if (low == "port") {
			return int64_t(6007);
		}
		return int64_t(0);
	}
	if (t == "number") {
		if (low == "fixed_dt") {
			return 0.0166667;
		}
		if (low == "length" || low == "fps") {
			return 1.0;
		}
		return 0.0;
	}
	if (t == "boolean") {
		return true;
	}
	if (t == "array") {
		Array a;
		if (low == "from" || low == "to") {
			a.push_back(int64_t(0));
			a.push_back(int64_t(0));
			a.push_back(int64_t(0));
			return a;
		}
		if (low == "atlas_coords" || low == "tile_size") {
			a.push_back(int64_t(0));
			a.push_back(int64_t(0));
			return a;
		}
		if (low == "ops") {
			Dictionary op;
			op["op"] = "add_node";
			op["parent"] = ".";
			op["name"] = "Child";
			op["type"] = "Node3D";
			a.push_back(op);
			return a;
		}
		if (low == "events") {
			Dictionary ev;
			ev["type"] = "key";
			ev["keycode"] = "D";
			a.push_back(ev);
			return a;
		}
		if (low == "cells") {
			Dictionary c;
			c["pos"] = Array();
			a.push_back(c);
			return a;
		}
		if (low == "keyframes") {
			Dictionary kf;
			kf["time"] = 0.0;
			kf["value"] = 0.0;
			a.push_back(kf);
			return a;
		}
		if (low == "outlines" || low == "polygons") {
			Array poly;
			Array p0, p1, p2;
			p0.push_back(0);
			p0.push_back(0);
			p1.push_back(64);
			p1.push_back(0);
			p2.push_back(64);
			p2.push_back(64);
			poly.push_back(p0);
			poly.push_back(p1);
			poly.push_back(p2);
			a.push_back(poly);
			return a;
		}
		return a;
	}
	if (t == "object") {
		Dictionary d;
		return d;
	}
	return "value";
}

static String format_arg_type(const Dictionary &p_schema) {
	String t = p_schema.get("type", "any");
	if (p_schema.has("enum")) {
		Array en = p_schema["enum"];
		Vector<String> vals;
		for (int i = 0; i < en.size(); i++) {
			vals.push_back(String(en[i]));
		}
		return t + " (" + String("|").join(vals) + ")";
	}
	if (t == "array" && p_schema.has("items")) {
		Dictionary items = p_schema["items"];
		String it = items.get("type", "");
		if (!it.is_empty()) {
			return "array<" + it + ">";
		}
	}
	return t;
}

static String build_example_op_json(const AuthoringCommandSpec &p_spec) {
	Dictionary args;
	Dictionary props = p_spec.args_schema.get("properties", Dictionary());
	Array req = p_spec.args_schema.get("required", Array());
	HashSet<String> included;

	for (int i = 0; i < req.size(); i++) {
		String k = req[i];
		Dictionary ps = props.has(k) ? Dictionary(props[k]) : Dictionary();
		args[k] = sample_value_for_arg(k, ps);
		included.insert(k);
	}

	// If no required args exist, include up to 2 representative optional args when helpful.
	if (included.is_empty() && !props.is_empty()) {
		Array pkeys = props.keys();
		int limit = MIN(2, pkeys.size());
		for (int i = 0; i < limit; i++) {
			String k = pkeys[i];
			Dictionary ps = props[k];
			if (p_spec.cmd == "system.ping" || p_spec.cmd == "sim.stop" || p_spec.cmd == "debug.clear") {
				break;
			}
			args[k] = sample_value_for_arg(k, ps);
		}
	}

	Dictionary op;
	op["cmd"] = p_spec.cmd;
	op["args"] = args;
	return JSON::stringify(op, "", false, true);
}

static bool is_subclass_of(const StringName &p_class, const StringName &p_ancestor) {
	if (p_class == p_ancestor) {
		return true;
	}
	return ClassDB::is_parent_class(p_class, p_ancestor);
}

struct CategoryDef {
	const char *id;
	const char *title;
	const char *description;
};

static const CategoryDef CLASS_CATEGORIES[] = {
	{ "core_nodes", "Core Scene & Infrastructure Nodes", "Root Node lifecycle, Viewports, Windows, CanvasLayer, Timers, HTTP, and Multiplayer nodes." },
	{ "2d_nodes", "2D Nodes (CanvasItem / Node2D)", "2D transforms, sprites, cameras, polygons, lights, particles, skeletons, and visibility nodes." },
	{ "3d_nodes", "3D Nodes (Node3D / VisualInstance3D)", "3D transforms, meshes, lights, cameras, environments, GI, occluders, CSG, skeletons, and particles." },
	{ "ui_controls", "UI Controls (Control)", "Layout containers, labels, buttons, inputs, rects, progress bars, trees, and popups." },
	{ "physics_2d_3d", "Physics 2D & 3D (Bodies, Areas, Shapes, Joints)", "Static/Rigid/Character/Animatable bodies, areas, collision shapes/polygons, raycasts, joints, and PhysicsMaterial." },
	{ "navigation", "Navigation 2D & 3D", "NavigationRegion2D/3D, NavigationAgent2D/3D, links, obstacles, NavigationMesh, and NavigationPolygon." },
	{ "rendering_materials", "Rendering, Meshes, Materials, Shaders & Textures", "Primitive/Array/MultiMesh, Standard/ORM/Shader/CanvasItem materials, shaders, textures, images, environments, and skies." },
	{ "animation_audio", "Animation, Rigging & Audio", "AnimationPlayer, AnimationTree, Animation/Library, Tween, AudioStreamPlayer*, AudioStream*, AudioEffect*, SkeletonProfile, BoneMap." },
	{ "tilemap_gridmap", "TileMap, TileSet & GridMap", "TileMapLayer, TileMap, TileSet, TileSetAtlasSource, TileData, GridMap, and MeshLibrary." },
	{ "resources", "Core Resources & Data Types", "Resource, PackedScene, Script, GDScript, Theme, StyleBox, Font, Curve, Gradient, Noise, InputEvent, AStar, and utility objects." },
	{ "servers", "Engine Servers & Singletons", "RenderingServer, RenderingDevice, PhysicsServer2D/3D, NavigationServer2D/3D, AudioServer, DisplayServer, Input, InputMap, Engine, OS, Time, ProjectSettings, Performance." },
};

static String classify_runtime_class(const StringName &p_class) {
	String s = String(p_class);

	// 1. Engine singletons & server classes.
	if (Engine::get_singleton()->has_singleton(p_class) ||
			s.ends_with("Server") || s.ends_with("Server2D") || s.ends_with("Server3D") ||
			s.begins_with("RenderingDevice") || s.begins_with("RD") ||
			s.begins_with("PhysicsDirect") || s.begins_with("PhysicsRay") || s.begins_with("PhysicsPoint") || s.begins_with("PhysicsShape") || s.begins_with("PhysicsTest") || s.begins_with("PhysicsServer") ||
			s.begins_with("AudioServer") || s.begins_with("DisplayServer") || s.begins_with("TextServer") ||
			s == "ClassDB" || s == "Engine" || s == "OS" || s == "Time" || s == "Input" || s == "InputMap" ||
			s == "ProjectSettings" || s == "ResourceLoader" || s == "ResourceSaver" || s == "ResourceUID" ||
			s == "Performance" || s == "Geometry2D" || s == "Geometry3D" || s == "TranslationServer" ||
			s == "WorkerThreadPool" || s == "XRServer" || s == "CameraServer" || s == "Marshalls") {
		return "servers";
	}

	// 2. TileMap / TileSet / GridMap.
	if (s.begins_with("TileMap") || s.begins_with("TileSet") || s == "TileData" || s == "GridMap" || s == "MeshLibrary") {
		return "tilemap_gridmap";
	}

	// 3. Navigation 2D & 3D.
	if (s.begins_with("Navigation")) {
		return "navigation";
	}

	// 4. Physics 2D & 3D.
	if (is_subclass_of(p_class, "CollisionObject2D") || is_subclass_of(p_class, "CollisionObject3D") ||
			is_subclass_of(p_class, "Joint2D") || is_subclass_of(p_class, "Joint3D") ||
			is_subclass_of(p_class, "Shape2D") || is_subclass_of(p_class, "Shape3D") ||
			s.begins_with("CollisionShape") || s.begins_with("CollisionPolygon") ||
			s.begins_with("RayCast") || s.begins_with("ShapeCast") ||
			s.begins_with("PhysicalBone") || s == "PhysicsMaterial" ||
			s == "VehicleWheel3D" || s == "SoftBody3D" || s == "SpringArm3D" ||
			s.begins_with("KinematicCollision")) {
		return "physics_2d_3d";
	}

	// 5. Animation, Rigging & Audio.
	if (is_subclass_of(p_class, "AnimationMixer") || is_subclass_of(p_class, "AnimationNode") ||
			is_subclass_of(p_class, "AudioStream") || is_subclass_of(p_class, "AudioEffect") ||
			is_subclass_of(p_class, "AudioEffectInstance") || is_subclass_of(p_class, "AudioStreamPlayback") ||
			s.begins_with("Animation") || s.begins_with("Audio") || s == "Tween" || s.ends_with("Tweener") ||
			s.begins_with("SkeletonProfile") || s == "BoneMap" || s.begins_with("Skin")) {
		return "animation_audio";
	}

	// 6. UI Controls.
	if (is_subclass_of(p_class, "Control")) {
		return "ui_controls";
	}

	// 7. 2D Nodes.
	if (is_subclass_of(p_class, "CanvasItem")) {
		return "2d_nodes";
	}

	// 8. 3D Nodes.
	if (is_subclass_of(p_class, "Node3D")) {
		return "3d_nodes";
	}

	// 9. Core Nodes (other Node subclasses).
	if (is_subclass_of(p_class, "Node")) {
		return "core_nodes";
	}

	// 10. Rendering, Meshes, Materials, Shaders & Textures.
	if (is_subclass_of(p_class, "Mesh") || is_subclass_of(p_class, "Material") ||
			is_subclass_of(p_class, "Shader") || is_subclass_of(p_class, "Texture") ||
			is_subclass_of(p_class, "VisualShaderNode") || is_subclass_of(p_class, "Occluder3D") ||
			is_subclass_of(p_class, "SkyMaterial") || is_subclass_of(p_class, "CameraAttributes") ||
			is_subclass_of(p_class, "CompositorEffect") || is_subclass_of(p_class, "LightmapGIData") ||
			s == "MultiMesh" || s == "Image" || s == "Environment" || s == "Sky" || s == "Compositor" ||
			s == "World2D" || s == "World3D" || s == "VoxelGIData" || s == "OccluderPolygon2D" ||
			s.begins_with("Lightmapper") || s.begins_with("SurfaceTool") || s.begins_with("MeshDataTool")) {
		return "rendering_materials";
	}

	// 11. Resources & remaining runtime classes.
	return "resources";
}

static String compositions_section_for_category(const String &p_cat) {
	if (p_cat == "3d_nodes") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Property or Child | Expected Type |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `MeshInstance3D` | `mesh` | `BoxMesh`, `SphereMesh`, `CapsuleMesh`, `CylinderMesh`, `PlaneMesh`, `ArrayMesh` |\n"
			   "| `MeshInstance3D` | `surface_material_override/0` or `material_override` | `StandardMaterial3D`, `ORMMaterial3D`, `ShaderMaterial` |\n"
			   "| `WorldEnvironment` | `environment` -> `sky` -> `sky_material` | `Environment` -> `Sky` -> `ProceduralSkyMaterial` / `PhysicalSkyMaterial` |\n"
			   "| `Camera3D` | `current = true` | Active 3D camera inside SubViewport/SceneTree |\n"
			   "| `DirectionalLight3D` / `OmniLight3D` / `SpotLight3D` | `shadow_enabled = true` | Lit shadows in Vulkan/D3D12 offscreen capture |\n"
			   "| `CSGCombiner3D` | children `CSGBox3D` / `CSGSphere3D` / `CSGCylinder3D` | `operation`: `0` (Union), `1` (Intersection), `2` (Subtraction) |\n"
			   "| `MultiMeshInstance3D` | `multimesh` | `MultiMesh` (populated via `geom.multimesh_populate`) |\n"
			   "| `LightmapGI` / `VoxelGI` | scene meshes with `gi_mode = 1` (STATIC) + UV2 | Baked via `bake.lightmap_gi` / `bake.voxel_gi` |\n\n";
	}
	if (p_cat == "2d_nodes") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Property or Child | Expected Type |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `Sprite2D` | `texture` | `Texture2D` (e.g. `res://assets/sprite.png` imported as `.ctex`) |\n"
			   "| `AnimatedSprite2D` | `sprite_frames` | `SpriteFrames` (created via `asset.slice_sprite_sheet`) |\n"
			   "| `Camera2D` | `enabled = true` | Active 2D camera |\n"
			   "| `LightOccluder2D` | `occluder` | `OccluderPolygon2D` (or generated via `geom.sprite_to_occluder`) |\n"
			   "| `Skeleton2D` | children `Bone2D` | 2D bone hierarchy (`rig.skeleton2d_overwrite_rest`) |\n\n";
	}
	if (p_cat == "physics_2d_3d") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Required Child / Property | Expected Type |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `StaticBody3D` / `RigidBody3D` / `CharacterBody3D` / `Area3D` | Child `CollisionShape3D` (`shape`) | `BoxShape3D`, `SphereShape3D`, `CapsuleShape3D`, `CylinderShape3D`, `ConvexPolygonShape3D`, `ConcavePolygonShape3D` |\n"
			   "| `StaticBody2D` / `RigidBody2D` / `CharacterBody2D` / `Area2D` | Child `CollisionShape2D` (`shape`) or `CollisionPolygon2D` | `RectangleShape2D`, `CircleShape2D`, `CapsuleShape2D`, `ConvexPolygonShape2D` |\n"
			   "| `RigidBody3D` / `StaticBody3D` | `physics_material_override` | `PhysicsMaterial` (`friction`, `bounce`) |\n"
			   "| `RayCast3D` / `RayCast2D` | `target_position`, `enabled = true`, `collision_mask` | Direct raycast node (or use `sim.query_physics`) |\n\n";
	}
	if (p_cat == "ui_controls") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Child / Property | Expected Type |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `CanvasLayer` | Child `Control` / `ColorRect` / `Label` / `VBoxContainer` | Screen-space HUD overlay over 3D/2D scenes |\n"
			   "| `Control` | `theme` | `Theme` resource |\n"
			   "| `TextureRect` | `texture` | `Texture2D` |\n"
			   "| `Label` / `Button` | `text` | `String` |\n\n";
	}
	if (p_cat == "tilemap_gridmap") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Property | Expected Type & Authoring Command |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `TileMapLayer` | `tile_set` | `TileSet` (`.tres`, authored via `tileset.*`, painted via `tilemap.*`) |\n"
			   "| `TileSet` | sources (`TileSetAtlasSource`) | Added via `tileset.auto_slice_atlas`, physics via `tileset.set_tile_physics` |\n"
			   "| `GridMap` | `mesh_library` | `MeshLibrary` (`.meshlib`, baked via `bake.mesh_library`, populated via `gridmap.*`) |\n\n";
	}
	if (p_cat == "navigation") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Property | Expected Type & Authoring Command |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `NavigationRegion3D` | `navigation_mesh` | `NavigationMesh` (baked via `bake.navigation_mesh_3d`) |\n"
			   "| `NavigationRegion2D` | `navigation_polygon` | `NavigationPolygon` (authored via `navpoly.set_outlines` + `bake.navigation_polygon_2d`) |\n"
			   "| `NavigationAgent3D` / `2D` | Child of `CharacterBody3D` / `Node2D` | Runtime pathfinding agent |\n\n";
	}
	if (p_cat == "animation_audio") {
		return "## Valid Node & Resource Compositions\n\n"
			   "| Parent / Node | Property / Resource | Expected Type & Authoring Command |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `AnimationPlayer` | `libraries` | `AnimationLibrary` containing `Animation` resources (`anim.create_library`, `anim.create`, `anim.add_track`, `anim.set_keyframes`) |\n"
			   "| `AudioStreamPlayer` / `2D` / `3D` | `stream` | `AudioStreamWAV`, `AudioStreamOggVorbis`, `AudioStreamMP3` |\n"
			   "| `BoneMap` | `profile` | `SkeletonProfileHumanoid` (`rig.generate_bone_map`, `rig.retarget_skeleton`) |\n\n";
	}
	if (p_cat == "rendering_materials") {
		return "## Valid Resource Compositions\n\n"
			   "| Resource | Property | Expected Type |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `StandardMaterial3D` | `albedo_color`, `albedo_texture`, `metallic`, `roughness`, `emission` | `Color` (`[r,g,b,a]` or `#rrggbb`), `Texture2D`, `float` |\n"
			   "| `ShaderMaterial` | `shader`, `shader_parameter/<name>` | `Shader` (`.gdshader`, validated via `script.validate`) |\n"
			   "| `Environment` | `background_mode` (`2`=Sky), `sky`, `ambient_light_source` | `Sky` with `ProceduralSkyMaterial` |\n\n";
	}
	if (p_cat == "core_nodes") {
		return "## Valid Node Compositions\n\n"
			   "| Node | Purpose | Key Properties |\n"
			   "| :--- | :--- | :--- |\n"
			   "| `Node` | Base scene tree node & autoload root | `name`, `script`, `process_mode` |\n"
			   "| `CanvasLayer` | Independent 2D/UI layer over 3D/2D camera | `layer`, `offset`, `follow_viewport_enabled` |\n"
			   "| `SubViewport` | Offscreen render target | `size`, `transparent_bg`, `render_target_update_mode` |\n"
			   "| `Timer` | Countdown signal emitter (`timeout`) | `wait_time`, `one_shot`, `autostart` |\n\n";
	}
	return String();
}

static String build_templates_md() {
	return "# Canonical Asset & Script Templates (`godot-agent`)\n\n"
		   "Minimal, parser-validated templates for `.tscn`, `.tres`, `.gd`, and `.gdshader` files.\n"
		   "Prefer daemon commands (`scene.create`, `scene.patch`, `resource.create`, `script.create`) over raw file writes so ClassDB types, UIDs, and atomic rollback stay guaranteed.\n\n"
		   "## 1. Minimal 3D Scene (`.tscn`)\n\n"
		   "```ini\n"
		   "[gd_scene load_steps=6 format=3]\n\n"
		   "[sub_resource type=\"ProceduralSkyMaterial\" id=\"SkyMat\"]\n\n"
		   "[sub_resource type=\"Sky\" id=\"SkyRes\"]\n"
		   "sky_material = SubResource(\"SkyMat\")\n\n"
		   "[sub_resource type=\"Environment\" id=\"EnvRes\"]\n"
		   "background_mode = 2\n"
		   "sky = SubResource(\"SkyRes\")\n\n"
		   "[sub_resource type=\"BoxMesh\" id=\"BoxMesh_1\"]\n"
		   "size = Vector3(2, 2, 2)\n\n"
		   "[sub_resource type=\"StandardMaterial3D\" id=\"Mat_1\"]\n"
		   "albedo_color = Color(0.2, 0.7, 0.9, 1)\n\n"
		   "[node name=\"Main3D\" type=\"Node3D\"]\n\n"
		   "[node name=\"WorldEnvironment\" type=\"WorldEnvironment\" parent=\".\"]\n"
		   "environment = SubResource(\"EnvRes\")\n\n"
		   "[node name=\"Sun\" type=\"DirectionalLight3D\" parent=\".\"]\n"
		   "rotation_degrees = Vector3(-45, 30, 0)\n"
		   "shadow_enabled = true\n\n"
		   "[node name=\"Camera3D\" type=\"Camera3D\" parent=\".\"]\n"
		   "position = Vector3(0, 2.5, 6)\n"
		   "current = true\n\n"
		   "[node name=\"Cube\" type=\"MeshInstance3D\" parent=\".\"]\n"
		   "mesh = SubResource(\"BoxMesh_1\")\n"
		   "surface_material_override/0 = SubResource(\"Mat_1\")\n"
		   "```\n\n"
		   "## 2. Minimal 2D Scene (`.tscn`)\n\n"
		   "```ini\n"
		   "[gd_scene format=3]\n\n"
		   "[node name=\"Main2D\" type=\"Node2D\"]\n\n"
		   "[node name=\"Camera2D\" type=\"Camera2D\" parent=\".\"]\n"
		   "enabled = true\n\n"
		   "[node name=\"HUD\" type=\"CanvasLayer\" parent=\".\"]\n\n"
		   "[node name=\"StatusLabel\" type=\"Label\" parent=\"HUD\"]\n"
		   "offset_left = 16.0\n"
		   "offset_top = 16.0\n"
		   "text = \"READY\"\n"
		   "```\n\n"
		   "## 3. Minimal Resource (`.tres`)\n\n"
		   "```ini\n"
		   "[gd_resource type=\"StandardMaterial3D\" format=3]\n\n"
		   "[resource]\n"
		   "albedo_color = Color(0.9, 0.35, 0.15, 1)\n"
		   "roughness = 0.35\n"
		   "metallic = 0.1\n"
		   "```\n\n"
		   "## 4. Minimal Typed GDScript (`.gd`)\n\n"
		   "```gdscript\n"
		   "extends CharacterBody3D\n\n"
		   "@export var speed: float = 5.0\n"
		   "@export var jump_velocity: float = 4.5\n\n"
		   "var gravity: float = ProjectSettings.get_setting(\"physics/3d/default_gravity\")\n\n"
		   "func _physics_process(delta: float) -> void:\n"
		   "\tif not is_on_floor():\n"
		   "\t\tvelocity.y -= gravity * delta\n"
		   "\tvar dir := Input.get_axis(\"move_left\", \"move_right\")\n"
		   "\tvelocity.x = dir * speed\n"
		   "\tmove_and_slide()\n"
		   "```\n\n"
		   "## 5. Minimal Spatial & CanvasItem Shaders (`.gdshader`)\n\n"
		   "```glsl\n"
		   "shader_type spatial;\n"
		   "uniform vec4 tint : source_color = vec4(0.2, 0.8, 0.7, 1.0);\n"
		   "void fragment() {\n"
		   "\tALBEDO = tint.rgb;\n"
		   "\tROUGHNESS = 0.3;\n"
		   "}\n"
		   "```\n\n"
		   "```glsl\n"
		   "shader_type canvas_item;\n"
		   "uniform vec4 tint : source_color = vec4(1.0, 1.0, 1.0, 1.0);\n"
		   "void fragment() {\n"
		   "\tCOLOR = texture(TEXTURE, UV) * tint;\n"
		   "}\n"
		   "```\n";
}

static String build_errors_md() {
	String md = "# Diagnostic Error Codes & Recovery Reference (`godot-agent`)\n\n";
	md += "Every failed operation emits a structured `diagnostics[]` entry: `{op_index, code, target, message, expected_schema?}`.\n";
	md += "When `atomic: true` (default), any op failure rolls back all file mutations and closes dirty cached scenes.\n\n";
	md += "## Protocol, Schema & ClassDB Errors\n\n";
	md += "| Code | Cause | Deterministic Recovery |\n";
	md += "| :--- | :--- | :--- |\n";
	md += "| `PARSE_ERROR` | Malformed JSON input frame | Validate JSON syntax and UTF-8 encoding; ensure one JSON object per NDJSON line or accurate byte `Content-Length`. |\n";
	md += "| `INVALID_REQUEST` | Envelope missing `ops` array, non-boolean `atomic`, or invalid JSON-RPC 2.0 `method`/`params` | Send `{id, atomic?, ops:[{cmd, args}]}` or valid JSON-RPC 2.0 `{jsonrpc:\"2.0\", id, method, params}`. |\n";
	md += "| `UNKNOWN_COMMAND` | No registered service handles `cmd` | Query `system.schema` or check `docs/api/index.json` for exact `<domain>.<action>` name. |\n";
	md += "| `INVALID_ARGS` | Missing required argument, unknown arg when disallowed, or JSON type/enum mismatch | Read `diagnostic.expected_schema` and `docs/api/commands/<domain>.md`; supply exact arg names and types. |\n";
	md += "| `UNKNOWN_CLASS` | Class does not exist in `ClassDB` or is not instantiable | Call `system.list_classes` or inspect `docs/api/classes/*.md` for valid instantiable class names. |\n";
	md += "| `UNKNOWN_PROPERTY` | Property name does not exist on target class or attached script | Inspect `diagnostic.expected_schema.valid_properties` or call `system.class_info`. |\n";
	md += "| `INVALID_PROPERTY_TYPE` | Property value cannot be converted to Godot `Variant::Type` or enum hint | Match `diagnostic.expected_schema` (`Vector3` -> `[x,y,z]`, `Color` -> `[r,g,b,a]` or `#rrggbb`, `Object` -> `res://...` or `{class,properties}`). |\n";
	md += "| `MISSING_UID` | `uid://...` cannot be resolved in `ResourceUID` cache | Run `asset.scan` / `asset.import` with `deterministic_uid: true` or pass the `res://` path directly. |\n";
	md += "| `INVALID_UID` | Malformed `uid://` string | Use `asset.uid_resolve` with `res://` path and `ensure_uid: true`. |\n";
	md += "| `TRANSACTION_ROLLED_BACK` | Atomic batch aborted on an earlier op | Fix the failing op at `op_index` and re-run the batch; disk state is unchanged. |\n\n";

	md += "## Scene, Resource, FileSystem & Asset Errors\n\n";
	md += "| Code | Cause | Deterministic Recovery |\n";
	md += "| :--- | :--- | :--- |\n";
	md += "| `NODE_NOT_FOUND` | Node path does not exist inside scene or active sim tree | Call `scene.inspect` or `sim.query_tree` to verify exact relative node path (`\".\"` for root). |\n";
	md += "| `SCENE_NOT_FOUND` | Target `.tscn` file missing or unreadable | Create scene first with `scene.create` or check `res://` path casing. |\n";
	md += "| `SCENE_LOAD_FAILED` / `SCENE_INSTANTIATE_FAILED` | `.tscn` failed to parse or instantiate | Check broken external `res://` / `uid://` deps via `fs.deps` and `fs.fix_deps`. |\n";
	md += "| `RESOURCE_NOT_FOUND` | Target `.tres`/`.res` missing or failed to load | Create via `resource.create` or import raw asset via `asset.import`. |\n";
	md += "| `FILE_NOT_FOUND` | Source path does not exist on disk | Verify path relative to project root (`res://...`) and run `asset.scan`. |\n";
	md += "| `ALREADY_EXISTS` | Target path already exists and `overwrite: false` | Pass `overwrite: true` or choose a new destination path. |\n";
	md += "| `DEPENDENCY_CONFLICT` / `DEPENDENCY_BLOCKED` | `fs.remove` blocked because other scenes/resources reference the file | Inspect referrers with `fs.owners`, update or remove references first, or pass `force: true`. |\n";
	md += "| `IMPORT_FAILED` | Importer failed or unrecognized raw file format | Verify file bytes/extension, check `asset.get_import_options`, and retry `asset.import`. |\n";
	md += "| `IO_ERROR` / `SAVE_FAILED` / `LOAD_FAILED` | Filesystem read/write/save failure | Verify parent directory permissions, free disk space, and valid `res://` path. |\n";
	md += "| `INVALID_NODE_TYPE` / `INVALID_RESOURCE_TYPE` | Node/resource class does not match command expectation (e.g. non-`MeshInstance3D` for mesh op) | Verify node class via `scene.inspect` and pass the exact child node path. |\n\n";

	md += "## Script, Shader, Simulation, Baking, Export & Debugger Errors\n\n";
	md += "| Code | Cause | Deterministic Recovery |\n";
	md += "| :--- | :--- | :--- |\n";
	md += "| `GDSCRIPT_COMPILE_ERROR` | GDScript parser, analyzer, or compiler error in `script.validate` / `script.create` | Read `target` (`path:line`) and `message`; fix syntax/type error and re-run `script.patch` with `validate: true`. |\n";
	md += "| `SHADER_COMPILE_ERROR` | `ShaderLanguage` error in `.gdshader` | Fix reported line/symbol in shader code and re-validate via `script.validate` (`language: \"gdshader\"`). |\n";
	md += "| `RUNTIME_SCRIPT_ERROR` | Unhandled GDScript runtime error captured during `sim.step` / `debug.run_project` | Call `debug.get_diagnostics` to inspect `script`, `line`, `function`, `stack_trace`, and `locals`; patch script and re-simulate. |\n";
	md += "| `ENGINE_ERROR` / `ENGINE_WARNING` | Engine `ERR_PRINT` / `WARN_PRINT` emitted during execution | Read `debug.get_diagnostics` message & source location; resolve underlying engine call or resource state. |\n";
	md += "| `GPU_REQUIRED` | GPU command (`sim.step_and_capture`, `bake.lightmap_gi`, `bake.voxel_gi`) invoked under `--rendering-driver dummy` | Relaunch daemon with `--headless --rendering-driver vulkan` (or `d3d12`). |\n";
	md += "| `SIM_NOT_RUNNING` | `sim.step`, `sim.query_*`, or `sim.eval` called before `sim.start` | Call `sim.start` (or `sim.step_and_capture` with `scene_path`). |\n";
	md += "| `CAPTURE_FAILED` | Offscreen SubViewport texture capture or PNG write failed | Ensure GPU driver (`vulkan`/`d3d12`), active `Camera3D`/`Camera2D`, and writable `output_dir`. |\n";
	md += "| `EVAL_PARSE_ERROR` / `EVAL_EXEC_ERROR` | `sim.eval` expression failed to parse or execute | Check GDScript expression syntax and valid target `node_path`. |\n";
	md += "| `BAKE_FAILED` / `BAKE_NO_GEOMETRY` / `BAKE_ERROR_NO_MESHES` | Baking found no valid source geometry or failed | Ensure meshes exist under region, have `gi_mode = 1` (STATIC) and UV2 (`geom.mesh_unwrap_uv2`) for LightmapGI. |\n";
	md += "| `VHACD_FAILED` / `UNWRAP_FAILED` / `LOD_FAILED` / `OUTLINE_FAILED` | Geometry processing failed on mesh | Ensure non-empty triangle `ArrayMesh` (pass `convert_primitive_to_array_mesh: true` for primitives). |\n";
	md += "| `EMPTY_MESH` / `EMPTY_SILHOUETTE` / `EMPTY_SKELETON` / `EMPTY_CSG` | Input mesh, sprite alpha mask, skeleton, or CSG tree produced empty geometry | Populate valid non-transparent texture, mesh surfaces, bones, or CSG primitives first. |\n";
	md += "| `MISSING_TILESET` / `MISSING_MESH_LIBRARY` / `MISSING_NAVPOLY` | Node lacks required resource (`tile_set`, `mesh_library`, `navigation_polygon`) | Create and assign the required resource via `tileset.create`, `bake.mesh_library`, or `navpoly.set_outlines`. |\n";
	md += "| `EXPORT_FAILED` | Export preset missing, template binary missing, or PCK/EXE write failed | Upsert preset via `project.export_preset_upsert`, verify `templates/windows_{debug,release}_x86_64.exe` exists, and retry `project.export`. |\n";
	md += "| `DEBUG_SERVER_ERROR` / `NO_REMOTE_SESSION` / `PROCESS_LAUNCH_FAILED` | Remote debugger port busy, no connected peer, or executable launch failed | Start server on an open port (`debug.start_server`), launch target with `debug.run_project`, and poll via `debug.poll`. |\n";
	md += "| `INTERNAL_ERROR` | Unexpected internal failure | Inspect `message` and `stderr` log; retry with clean session state. |\n";
	return md;
}

} // namespace

Error AgentDocGenerator::generate(const String &p_output_dir) {
	String out_dir = p_output_dir.simplify_path();
	if (out_dir.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}
	if (!DirAccess::dir_exists_absolute(out_dir)) {
		Error mk_err = DirAccess::make_dir_recursive_absolute(out_dir);
		if (mk_err != OK) {
			ERR_PRINT(vformat("AgentDocGenerator: failed to create output directory '%s' (err %d).", out_dir, int(mk_err)));
			return mk_err;
		}
	}

	// 1. Introspect all registered AuthoringService commands (+ daemon built-in system.shutdown).
	Vector<AuthoringCommandSpec> all_specs = AuthoringServiceRegistry::get_all_command_specs();
	{
		AuthoringCommandSpec shutdown_spec;
		shutdown_spec.cmd = "system.shutdown";
		shutdown_spec.summary = "Built-in daemon command: gracefully stop a warm stdio or socket daemon and remove .godot/agent_daemon.json.";
		shutdown_spec.args_schema = AuthoringSchema::object();
		Dictionary rprops;
		rprops["shutting_down"] = AuthoringSchema::boolean_prop();
		shutdown_spec.result_schema = AuthoringSchema::object(rprops);
		all_specs.push_back(shutdown_spec);
	}

	HashMap<String, Vector<AuthoringCommandSpec>> specs_by_domain;
	Vector<String> domain_order;
	for (int i = 0; i < all_specs.size(); i++) {
		String dom = all_specs[i].cmd.get_slicec('.', 0);
		if (!specs_by_domain.has(dom)) {
			domain_order.push_back(dom);
		}
		specs_by_domain[dom].push_back(all_specs[i]);
	}
	domain_order.sort();

	Dictionary index_command_domains;
	int cmd_files_written = 0;
	for (int i = 0; i < domain_order.size(); i++) {
		const String &dom = domain_order[i];
		const Vector<AuthoringCommandSpec> &dspecs = specs_by_domain[dom];

		String md = vformat("# Daemon Commands: `%s.*`\n\n", dom);
		md += vformat("Namespace `%s` exposes **%d** commands. Invoke via `DaemonRequest` (`{\"id\":\"1\",\"ops\":[...]}`) or `tools/godot-agent-cli.py`.\n\n", dom, dspecs.size());

		Array cmd_names;
		for (int j = 0; j < dspecs.size(); j++) {
			const AuthoringCommandSpec &sp = dspecs[j];
			cmd_names.push_back(sp.cmd);

			Vector<String> tags;
			if (sp.mutates_project) {
				tags.push_back("mutates_project");
			}
			if (sp.requires_gpu) {
				tags.push_back("requires_gpu");
			}
			String tag_str = tags.is_empty() ? String() : (" `[" + String(", ").join(tags) + "]`");

			md += vformat("## `%s`%s\n\n", sp.cmd, tag_str);
			if (!sp.summary.is_empty()) {
				md += sp.summary + "\n\n";
			}

			Dictionary props = sp.args_schema.get("properties", Dictionary());
			Array req = sp.args_schema.get("required", Array());
			HashSet<String> req_set;
			for (int r = 0; r < req.size(); r++) {
				req_set.insert(String(req[r]));
			}

			if (!props.is_empty()) {
				md += "| Arg | Type | Req | Description |\n";
				md += "| :--- | :--- | :---: | :--- |\n";
				Array pkeys = props.keys();
				for (int p = 0; p < pkeys.size(); p++) {
					String pname = pkeys[p];
					Dictionary pschema = props[pname];
					String ptype = format_arg_type(pschema);
					String preq = req_set.has(pname) ? "yes" : "no";
					String pdesc = md_escape(pschema.get("description", ""));
					md += vformat("| `%s` | `%s` | %s | %s |\n", pname, ptype, preq, pdesc);
				}
				md += "\n";
			} else {
				md += "_No arguments (`args: {}`)._\n\n";
			}

			Dictionary rprops = sp.result_schema.get("properties", Dictionary());
			if (!rprops.is_empty()) {
				Array rkeys = rprops.keys();
				Vector<String> rparts;
				for (int r = 0; r < rkeys.size(); r++) {
					String rk = rkeys[r];
					Dictionary rs = rprops[rk];
					rparts.push_back(vformat("`%s`: `%s`", rk, format_arg_type(rs)));
				}
				md += "**Returns:** " + String(", ").join(rparts) + "\n\n";
			}

			md += "```json\n" + build_example_op_json(sp) + "\n```\n\n";
		}

		String rel_file = vformat("commands/%s.md", dom);
		Error werr = write_text_file(out_dir.path_join(rel_file), md);
		if (werr != OK) {
			return werr;
		}
		cmd_files_written++;

		Dictionary dom_entry;
		dom_entry["file"] = "docs/api/" + rel_file;
		dom_entry["count"] = dspecs.size();
		dom_entry["commands"] = cmd_names;
		index_command_domains[dom] = dom_entry;
	}

	// 2. Introspect live ClassDB (strictly API_CORE runtime classes).
	LocalVector<StringName> all_classes;
	ClassDB::get_class_list(all_classes);

	HashMap<String, Vector<String>> classes_by_cat;
	Dictionary class_to_category;
	int total_runtime_classes = 0;

	for (const StringName &cn : all_classes) {
		if (ClassDB::get_api_type(cn) != ClassDB::API_CORE) {
			continue;
		}
		if (!ClassDB::is_class_exposed(cn)) {
			continue;
		}
		String cname = String(cn);
		if (cname.begins_with("_")) {
			continue;
		}
		String cat = classify_runtime_class(cn);
		classes_by_cat[cat].push_back(cname);
		class_to_category[cname] = cat;
		total_runtime_classes++;
	}

	Dictionary index_class_categories;
	int class_files_written = 0;
	const size_t cat_count = sizeof(CLASS_CATEGORIES) / sizeof(CLASS_CATEGORIES[0]);

	for (size_t ci = 0; ci < cat_count; ci++) {
		const CategoryDef &cdef = CLASS_CATEGORIES[ci];
		String cat_id = String(cdef.id);
		Vector<String> &cnames = classes_by_cat[cat_id];
		cnames.sort();

		String md = vformat("# Runtime ClassDB Reference: %s (`%s`)\n\n", String(cdef.title), cat_id);
		md += vformat("%s (**%d** `API_CORE` classes).\n", String(cdef.description), cnames.size());
		md += "Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.\n\n";
		md += compositions_section_for_category(cat_id);

		Array key_classes;
		for (int i = 0; i < cnames.size(); i++) {
			const String &cname = cnames[i];
			StringName sn(cname);
			String parent = String(ClassDB::get_parent_class(sn));
			bool inst = ClassDB::can_instantiate(sn);
			if (key_classes.size() < 20 && (inst || cat_id == "servers")) {
				key_classes.push_back(cname);
			}

			md += vformat("## `%s`", cname);
			if (!parent.is_empty()) {
				md += vformat(" : `%s`", parent);
			}
			md += inst ? " `[instantiable]`\n\n" : " `[abstract/singleton]`\n\n";

			// Own properties from live ClassDB (including live default values for instantiable classes).
			bool can_query_defaults = inst && !ClassDB::is_virtual(sn) && !cname.begins_with("OpenXR") && !cname.begins_with("XR") && cname != "ProjectSettings";
			List<PropertyInfo> props;
			ClassDB::get_property_list(sn, &props, true);
			Vector<String> prop_lines;
			for (const PropertyInfo &pi : props) {
				if (pi.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_SUBGROUP | PROPERTY_USAGE_CATEGORY | PROPERTY_USAGE_INTERNAL)) {
					continue;
				}
				if (!(pi.usage & (PROPERTY_USAGE_STORAGE | PROPERTY_USAGE_EDITOR))) {
					continue;
				}
				if (pi.name.is_empty()) {
					continue;
				}
				String tstr = Variant::get_type_name(pi.type);
				if (pi.type == Variant::OBJECT && !pi.hint_string.is_empty()) {
					tstr = pi.hint_string;
				} else if (pi.type == Variant::INT && pi.hint == PROPERTY_HINT_ENUM && !pi.hint_string.is_empty()) {
					tstr = "int enum(" + pi.hint_string + ")";
				} else if (pi.type == Variant::INT && pi.hint == PROPERTY_HINT_FLAGS && !pi.hint_string.is_empty()) {
					tstr = "int flags(" + pi.hint_string + ")";
				}
				String def_str;
				if (can_query_defaults && pi.type != Variant::OBJECT) {
					bool valid_def = false;
					Variant def_val = ClassDB::class_get_default_property_value(sn, pi.name, &valid_def);
					if (valid_def && def_val.get_type() != Variant::OBJECT && def_val.get_type() != Variant::NIL) {
						String dval = DocData::get_default_value_string(def_val);
						if (!dval.is_empty() && dval.length() <= 64) {
							def_str = " = `" + md_escape(dval) + "`";
						}
					}
				}
				prop_lines.push_back(vformat("- `%s`: `%s`%s", pi.name, md_escape(tstr), def_str));
			}
			if (!prop_lines.is_empty()) {
				md += "**Properties:**\n" + String("\n").join(prop_lines) + "\n\n";
			}

			// Own enums from live ClassDB.
			List<StringName> enums;
			ClassDB::get_enum_list(sn, &enums, true);
			if (!enums.is_empty()) {
				Vector<String> enum_lines;
				for (const StringName &en : enums) {
					List<StringName> consts;
					ClassDB::get_enum_constants(sn, en, &consts, true);
					Vector<String> cv;
					for (const StringName &c : consts) {
						bool valid = false;
						int64_t val = ClassDB::get_integer_constant(sn, c, &valid);
						if (valid) {
							cv.push_back(vformat("%s=%d", String(c), val));
						}
					}
					if (!cv.is_empty()) {
						enum_lines.push_back(vformat("- `%s`: %s", String(en), String(", ").join(cv)));
					}
				}
				if (!enum_lines.is_empty()) {
					md += "**Enums:**\n" + String("\n").join(enum_lines) + "\n\n";
				}
			}

			// Own signals from live ClassDB.
			List<MethodInfo> sigs;
			ClassDB::get_signal_list(sn, &sigs, true);
			if (!sigs.is_empty()) {
				Vector<String> sig_parts;
				for (const MethodInfo &mi : sigs) {
					Vector<String> arg_parts;
					for (const PropertyInfo &a : mi.arguments) {
						String at = Variant::get_type_name(a.type);
						if (a.type == Variant::OBJECT && !a.class_name.is_empty()) {
							at = String(a.class_name);
						}
						arg_parts.push_back(vformat("%s: %s", a.name, at));
					}
					sig_parts.push_back(vformat("`%s(%s)`", mi.name, String(", ").join(arg_parts)));
				}
				md += "**Signals:** " + String(", ").join(sig_parts) + "\n\n";
			}
		}

		String rel_file = vformat("classes/%s.md", cat_id);
		Error werr = write_text_file(out_dir.path_join(rel_file), md);
		if (werr != OK) {
			return werr;
		}
		class_files_written++;

		Dictionary cat_entry;
		cat_entry["file"] = "docs/api/" + rel_file;
		cat_entry["count"] = cnames.size();
		cat_entry["description"] = String(cdef.description);
		cat_entry["key_classes"] = key_classes;
		index_class_categories[cat_id] = cat_entry;
	}

	// 4. Emit templates.md and errors.md.
	Error terr = write_text_file(out_dir.path_join("templates.md"), build_templates_md());
	if (terr != OK) {
		return terr;
	}
	Error eerr = write_text_file(out_dir.path_join("errors.md"), build_errors_md());
	if (eerr != OK) {
		return eerr;
	}

	// 5. Emit index.json.
	Dictionary idx;
	idx["schema_version"] = "1.0.0";
	idx["engine_version"] = String(GODOT_VERSION_FULL_CONFIG);
	idx["command_count"] = all_specs.size();
	idx["command_domain_count"] = domain_order.size();
	idx["runtime_class_count"] = total_runtime_classes;
	idx["class_category_count"] = int(cat_count);
	idx["command_domains"] = index_command_domains;
	idx["class_categories"] = index_class_categories;
	idx["templates"] = "docs/api/templates.md";
	idx["errors"] = "docs/api/errors.md";
	idx["diagnostic_codes"] = ProtocolSchema::get_diagnostic_codes();
	idx["class_to_category"] = class_to_category;

	Error ierr = write_text_file(out_dir.path_join("index.json"), JSON::stringify(idx, "  ", true, true) + "\n");
	if (ierr != OK) {
		return ierr;
	}

	// Release any cached ClassDB default values before exit to guarantee 0 ObjectDB leaks.
	ClassDB::cleanup_defaults();

	OS::get_singleton()->print(
			"AgentDocGenerator: generated %d command domain files (%d commands), %d class category files (%d API_CORE classes), templates.md, errors.md, and index.json into '%s'.\n",
			cmd_files_written,
			int(all_specs.size()),
			class_files_written,
			total_runtime_classes,
			out_dir.utf8().get_data());
	return OK;
}
