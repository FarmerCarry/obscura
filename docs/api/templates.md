# Canonical Asset & Script Templates (`godot-agent`)

Minimal, parser-validated templates for `.tscn`, `.tres`, `.gd`, and `.gdshader` files.
Prefer daemon commands (`scene.create`, `scene.patch`, `resource.create`, `script.create`) over raw file writes so ClassDB types, UIDs, and atomic rollback stay guaranteed.

## 1. Minimal 3D Scene (`.tscn`)

```ini
[gd_scene load_steps=6 format=3]

[sub_resource type="ProceduralSkyMaterial" id="SkyMat"]

[sub_resource type="Sky" id="SkyRes"]
sky_material = SubResource("SkyMat")

[sub_resource type="Environment" id="EnvRes"]
background_mode = 2
sky = SubResource("SkyRes")

[sub_resource type="BoxMesh" id="BoxMesh_1"]
size = Vector3(2, 2, 2)

[sub_resource type="StandardMaterial3D" id="Mat_1"]
albedo_color = Color(0.2, 0.7, 0.9, 1)

[node name="Main3D" type="Node3D"]

[node name="WorldEnvironment" type="WorldEnvironment" parent="."]
environment = SubResource("EnvRes")

[node name="Sun" type="DirectionalLight3D" parent="."]
rotation_degrees = Vector3(-45, 30, 0)
shadow_enabled = true

[node name="Camera3D" type="Camera3D" parent="."]
position = Vector3(0, 2.5, 6)
current = true

[node name="Cube" type="MeshInstance3D" parent="."]
mesh = SubResource("BoxMesh_1")
surface_material_override/0 = SubResource("Mat_1")
```

## 2. Minimal 2D Scene (`.tscn`)

```ini
[gd_scene format=3]

[node name="Main2D" type="Node2D"]

[node name="Camera2D" type="Camera2D" parent="."]
enabled = true

[node name="HUD" type="CanvasLayer" parent="."]

[node name="StatusLabel" type="Label" parent="HUD"]
offset_left = 16.0
offset_top = 16.0
text = "READY"
```

## 3. Minimal Resource (`.tres`)

```ini
[gd_resource type="StandardMaterial3D" format=3]

[resource]
albedo_color = Color(0.9, 0.35, 0.15, 1)
roughness = 0.35
metallic = 0.1
```

## 4. Minimal Typed GDScript (`.gd`)

```gdscript
extends CharacterBody3D

@export var speed: float = 5.0
@export var jump_velocity: float = 4.5

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")

func _physics_process(delta: float) -> void:
	if not is_on_floor():
		velocity.y -= gravity * delta
	var dir := Input.get_axis("move_left", "move_right")
	velocity.x = dir * speed
	move_and_slide()
```

## 5. Minimal Spatial & CanvasItem Shaders (`.gdshader`)

```glsl
shader_type spatial;
uniform vec4 tint : source_color = vec4(0.2, 0.8, 0.7, 1.0);
void fragment() {
	ALBEDO = tint.rgb;
	ROUGHNESS = 0.3;
}
```

```glsl
shader_type canvas_item;
uniform vec4 tint : source_color = vec4(1.0, 1.0, 1.0, 1.0);
void fragment() {
	COLOR = texture(TEXTURE, UV) * tint;
}
```
