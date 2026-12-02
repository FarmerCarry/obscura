extends SceneTree

var _vp: SubViewport
var _out_path: String
var _frame_count: int = 0

func _resolve_out_path() -> String:
	var user_args := OS.get_cmdline_user_args()
	for i in range(user_args.size()):
		if user_args[i] == "--out" and i + 1 < user_args.size():
			return user_args[i + 1]
	var env_out := OS.get_environment("SMOKE_OUT")
	if not env_out.is_empty():
		return env_out
	return ProjectSettings.globalize_path("res://qa/phase2_smoke.png")

func _initialize() -> void:
	_out_path = _resolve_out_path()

	_vp = SubViewport.new()
	_vp.name = "OffscreenSmokeVP"
	_vp.size = Vector2i(256, 256)
	_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	_vp.transparent_bg = false
	_vp.own_world_3d = true
	root.add_child(_vp)

	# 3D Environment
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.14, 0.22, 0.36, 1.0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.35, 0.42, 0.55, 1.0)
	env.ambient_light_energy = 0.6

	var world_env := WorldEnvironment.new()
	world_env.environment = env
	_vp.add_child(world_env)

	# Directional Light
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-40.0, 35.0, 0.0)
	light.light_color = Color(1.0, 0.96, 0.88, 1.0)
	light.light_energy = 1.8
	light.shadow_enabled = true
	_vp.add_child(light)

	# Ground plane
	var floor_mesh := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(8.0, 8.0)
	floor_mesh.mesh = plane
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.24, 0.27, 0.32, 1.0)
	floor_mat.roughness = 0.85
	floor_mesh.material_override = floor_mat
	floor_mesh.position = Vector3(0.0, -0.7, 0.0)
	_vp.add_child(floor_mesh)

	# Lit Hero Box
	var box_inst := MeshInstance3D.new()
	var box_mesh := BoxMesh.new()
	box_mesh.size = Vector3(1.1, 1.1, 1.1)
	box_inst.mesh = box_mesh
	var box_mat := StandardMaterial3D.new()
	box_mat.albedo_color = Color(0.95, 0.42, 0.16, 1.0)
	box_mat.roughness = 0.35
	box_mat.metallic = 0.15
	box_inst.material_override = box_mat
	box_inst.position = Vector3(-0.35, 0.0, 0.0)
	box_inst.rotation_degrees = Vector3(18.0, 34.0, 8.0)
	_vp.add_child(box_inst)

	# Lit Accent Sphere
	var sphere_inst := MeshInstance3D.new()
	var sphere_mesh := SphereMesh.new()
	sphere_mesh.radius = 0.48
	sphere_mesh.height = 0.96
	sphere_inst.mesh = sphere_mesh
	var sphere_mat := StandardMaterial3D.new()
	sphere_mat.albedo_color = Color(0.18, 0.82, 0.72, 1.0)
	sphere_mat.roughness = 0.25
	sphere_mat.metallic = 0.2
	sphere_inst.material_override = sphere_mat
	sphere_inst.position = Vector3(0.75, -0.18, 0.35)
	_vp.add_child(sphere_inst)

	# Camera3D
	var cam := Camera3D.new()
	cam.position = Vector3(0.15, 1.25, 3.0)
	cam.look_at_from_position(cam.position, Vector3(0.1, -0.1, 0.0), Vector3.UP)
	cam.current = true
	_vp.add_child(cam)

	# 2D Control UI Overlay (Panel + Label)
	var ui_root := Control.new()
	ui_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_vp.add_child(ui_root)

	var banner := ColorRect.new()
	banner.color = Color(0.05, 0.07, 0.12, 0.82)
	banner.position = Vector2(8, 8)
	banner.size = Vector2(240, 34)
	ui_root.add_child(banner)

	var label := Label.new()
	label.text = "HEADLESS GPU OK"
	label.position = Vector2(16, 14)
	label.size = Vector2(224, 24)
	label.add_theme_color_override("font_color", Color(0.98, 0.98, 0.98, 1.0))
	ui_root.add_child(label)

func _process(_delta: float) -> bool:
	_frame_count += 1
	if _frame_count < 2:
		RenderingServer.force_draw(false)
		return false

	RenderingServer.force_draw(false)
	RenderingServer.force_sync()

	var tex := _vp.get_texture()
	if tex == null:
		push_error("SubViewport texture is null")
		quit(2)
		return true

	var img := tex.get_image()
	if img == null or img.is_empty():
		push_error("SubViewport image is null or empty")
		quit(3)
		return true

	var out_dir := _out_path.get_base_dir()
	if not out_dir.is_empty():
		DirAccess.make_dir_recursive_absolute(out_dir)

	var save_err := img.save_png(_out_path)
	if save_err != OK:
		push_error("Failed to save PNG to %s (err=%d)" % [_out_path, save_err])
		quit(4)
		return true

	var w := img.get_width()
	var h := img.get_height()
	var n := float(w * h)
	var sum_luma := 0.0
	var sum_sq := 0.0
	var non_black := 0
	var min_luma := 1.0
	var max_luma := 0.0
	var distinct := {}

	for y in range(h):
		for x in range(w):
			var c := img.get_pixel(x, y)
			var luma := 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
			sum_luma += luma
			sum_sq += luma * luma
			if luma < min_luma:
				min_luma = luma
			if luma > max_luma:
				max_luma = luma
			if c.r > 0.01 or c.g > 0.01 or c.b > 0.01:
				non_black += 1
			var q := (int(c.r * 15.0) << 8) | (int(c.g * 15.0) << 4) | int(c.b * 15.0)
			distinct[q] = true

	var mean := sum_luma / n
	var variance := maxf(0.0, (sum_sq / n) - (mean * mean))
	var adapter := RenderingServer.get_video_adapter_name()
	var api := RenderingServer.get_current_rendering_method()

	var summary := {
		"out_path": _out_path,
		"width": w,
		"height": h,
		"adapter": adapter,
		"rendering_method": api,
		"mean_luma": snappedf(mean, 0.0001),
		"variance": snappedf(variance, 0.000001),
		"min_luma": snappedf(min_luma, 0.0001),
		"max_luma": snappedf(max_luma, 0.0001),
		"non_black_pixels": non_black,
		"quantized_colors": distinct.size(),
	}
	print("SMOKE_RESULT=" + JSON.stringify(summary))

	if variance <= 0.0001 or non_black < 1000 or distinct.size() < 8:
		push_error("Rendered frame appears blank or flat: " + JSON.stringify(summary))
		quit(5)
		return true

	quit(0)
	return true
