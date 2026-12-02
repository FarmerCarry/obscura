# Runtime ClassDB Reference: Core Scene & Infrastructure Nodes (`core_nodes`)

Root Node lifecycle, Viewports, Windows, CanvasLayer, Timers, HTTP, and Multiplayer nodes. (**23** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node Compositions

| Node | Purpose | Key Properties |
| :--- | :--- | :--- |
| `Node` | Base scene tree node & autoload root | `name`, `script`, `process_mode` |
| `CanvasLayer` | Independent 2D/UI layer over 3D/2D camera | `layer`, `offset`, `follow_viewport_enabled` |
| `SubViewport` | Offscreen render target | `size`, `transparent_bg`, `render_target_update_mode` |
| `Timer` | Countdown signal emitter (`timeout`) | `wait_time`, `one_shot`, `autostart` |

## `AcceptDialog` : `Window` `[instantiable]`

**Properties:**
- `ok_button_text`: `String` = `""`
- `dialog_text`: `String` = `""`
- `dialog_hide_on_ok`: `bool` = `true`
- `dialog_close_on_escape`: `bool` = `true`
- `dialog_autowrap`: `bool` = `false`

**Signals:** `confirmed()`, `canceled()`, `custom_action(action: StringName)`

## `CanvasLayer` : `Node` `[instantiable]`

**Properties:**
- `layer`: `int` = `1`
- `visible`: `bool` = `true`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `rotation`: `float` = `0.0`
- `scale`: `Vector2` = `Vector2(1, 1)`
- `transform`: `Transform2D` = `Transform2D(1, 0, 0, 1, 0, 0)`
- `follow_viewport_enabled`: `bool` = `false`
- `follow_viewport_scale`: `float` = `1.0`

**Signals:** `visibility_changed()`

## `ConfirmationDialog` : `AcceptDialog` `[instantiable]`

**Properties:**
- `cancel_button_text`: `String` = `"Cancel"`

## `FileDialog` : `ConfirmationDialog` `[instantiable]`

**Properties:**
- `mode_overrides_title`: `bool` = `true`
- `file_mode`: `int enum(Open File,Open Files,Open Folder,Open Any,Save)` = `4`
- `display_mode`: `int enum(Thumbnails,List)` = `0`
- `access`: `int enum(Resources,User Data,File System)` = `0`
- `root_subfolder`: `String` = `""`
- `filters`: `PackedStringArray` = `PackedStringArray()`
- `filename_filter`: `String` = `""`
- `show_hidden_files`: `bool` = `false`
- `use_native_dialog`: `bool` = `false`
- `option_count`: `int` = `0`
- `hidden_files_toggle_enabled`: `bool` = `true`
- `file_filter_toggle_enabled`: `bool` = `true`
- `file_sort_options_enabled`: `bool` = `true`
- `folder_creation_enabled`: `bool` = `true`
- `favorites_enabled`: `bool` = `true`
- `recent_list_enabled`: `bool` = `true`
- `layout_toggle_enabled`: `bool` = `true`
- `overwrite_warning_enabled`: `bool` = `true`
- `deleting_enabled`: `bool` = `true`
- `navigation_buttons_enabled`: `bool` = `true`
- `drive_selector_enabled`: `bool` = `true`
- `filters_enabled`: `bool` = `true`

**Enums:**
- `FileMode`: FILE_MODE_OPEN_FILE=0, FILE_MODE_OPEN_FILES=1, FILE_MODE_OPEN_DIR=2, FILE_MODE_OPEN_ANY=3, FILE_MODE_SAVE_FILE=4
- `Access`: ACCESS_RESOURCES=0, ACCESS_USERDATA=1, ACCESS_FILESYSTEM=2
- `DisplayMode`: DISPLAY_THUMBNAILS=0, DISPLAY_LIST=1
- `Customization`: CUSTOMIZATION_HIDDEN_FILES=0, CUSTOMIZATION_CREATE_FOLDER=1, CUSTOMIZATION_FILE_FILTER=2, CUSTOMIZATION_FILE_SORT=3, CUSTOMIZATION_FAVORITES=4, CUSTOMIZATION_RECENT=5, CUSTOMIZATION_LAYOUT=6, CUSTOMIZATION_OVERWRITE_WARNING=7, CUSTOMIZATION_DELETE=8, CUSTOMIZATION_NAVIGATION_BUTTONS=9, CUSTOMIZATION_DRIVE_SELECTOR=10, CUSTOMIZATION_FILTERS=11

**Signals:** `file_selected(path: String)`, `files_selected(paths: PackedStringArray)`, `dir_selected(dir: String)`, `filename_filter_changed(filter: String)`

## `HTTPRequest` : `Node` `[instantiable]`

**Properties:**
- `download_file`: `String` = `""`
- `download_chunk_size`: `int` = `65536`
- `keep_partial_download`: `bool` = `false`
- `append_to_download_file`: `bool` = `false`
- `use_threads`: `bool` = `false`
- `accept_gzip`: `bool` = `true`
- `body_size_limit`: `int` = `-1`
- `max_redirects`: `int` = `8`
- `timeout`: `float` = `0.0`

**Enums:**
- `Result`: RESULT_SUCCESS=0, RESULT_CHUNKED_BODY_SIZE_MISMATCH=1, RESULT_CANT_CONNECT=2, RESULT_CANT_RESOLVE=3, RESULT_CONNECTION_ERROR=4, RESULT_TLS_HANDSHAKE_ERROR=5, RESULT_NO_RESPONSE=6, RESULT_BODY_SIZE_LIMIT_EXCEEDED=7, RESULT_BODY_DECOMPRESS_FAILED=8, RESULT_REQUEST_FAILED=9, RESULT_DOWNLOAD_FILE_CANT_OPEN=10, RESULT_DOWNLOAD_FILE_WRITE_ERROR=11, RESULT_REDIRECT_LIMIT_REACHED=12, RESULT_TIMEOUT=13

**Signals:** `request_completed(result: int, response_code: int, headers: PackedStringArray, body: PackedByteArray)`

## `InstancePlaceholder` : `Node` `[abstract/singleton]`

## `MissingNode` : `Node` `[instantiable]`

## `MultiplayerSpawner` : `Node` `[instantiable]`

**Properties:**
- `spawn_path`: `NodePath` = `NodePath("")`
- `spawn_limit`: `int` = `0`

**Signals:** `despawned(node: Node)`, `spawned(node: Node)`

## `MultiplayerSynchronizer` : `Node` `[instantiable]`

**Properties:**
- `root_path`: `NodePath` = `NodePath("..")`
- `replication_interval`: `float` = `0.0`
- `delta_interval`: `float` = `0.0`
- `replication_config`: `SceneReplicationConfig`
- `visibility_update_mode`: `int enum(Idle,Physics,None)` = `0`
- `public_visibility`: `bool` = `true`

**Enums:**
- `VisibilityUpdateMode`: VISIBILITY_PROCESS_IDLE=0, VISIBILITY_PROCESS_PHYSICS=1, VISIBILITY_PROCESS_NONE=2

**Signals:** `synchronized()`, `delta_synchronized()`, `visibility_changed(for_peer: int)`

## `Node` : `Object` `[instantiable]`

**Properties:**
- `unique_name_in_owner`: `bool` = `false`
- `process_mode`: `int enum(Inherit,Pausable,When Paused,Always,Disabled)` = `0`
- `process_priority`: `int` = `0`
- `process_physics_priority`: `int` = `0`
- `process_thread_group`: `int enum(Inherit,Main Thread,Sub Thread)` = `0`
- `process_thread_group_order`: `int`
- `process_thread_messages`: `int flags(Process,Physics Process)`
- `physics_interpolation_mode`: `int enum(Inherit,On,Off)` = `0`
- `auto_translate_mode`: `int enum(Inherit,Always,Disabled)` = `0`
- `editor_description`: `String` = `""`

**Enums:**
- `ProcessMode`: PROCESS_MODE_INHERIT=0, PROCESS_MODE_PAUSABLE=1, PROCESS_MODE_WHEN_PAUSED=2, PROCESS_MODE_ALWAYS=3, PROCESS_MODE_DISABLED=4
- `ProcessThreadGroup`: PROCESS_THREAD_GROUP_INHERIT=0, PROCESS_THREAD_GROUP_MAIN_THREAD=1, PROCESS_THREAD_GROUP_SUB_THREAD=2
- `ProcessThreadMessages`: FLAG_PROCESS_THREAD_MESSAGES=1, FLAG_PROCESS_THREAD_MESSAGES_PHYSICS=2, FLAG_PROCESS_THREAD_MESSAGES_ALL=3
- `PhysicsInterpolationMode`: PHYSICS_INTERPOLATION_MODE_INHERIT=0, PHYSICS_INTERPOLATION_MODE_ON=1, PHYSICS_INTERPOLATION_MODE_OFF=2
- `DuplicateFlags`: DUPLICATE_SIGNALS=1, DUPLICATE_GROUPS=2, DUPLICATE_SCRIPTS=4, DUPLICATE_USE_INSTANTIATION=8, DUPLICATE_INTERNAL_STATE=16, DUPLICATE_DEFAULT=15
- `InternalMode`: INTERNAL_MODE_DISABLED=0, INTERNAL_MODE_FRONT=1, INTERNAL_MODE_BACK=2
- `AutoTranslateMode`: AUTO_TRANSLATE_MODE_INHERIT=0, AUTO_TRANSLATE_MODE_ALWAYS=1, AUTO_TRANSLATE_MODE_DISABLED=2

**Signals:** `ready()`, `renamed()`, `tree_entered()`, `tree_exiting()`, `tree_exited()`, `child_entered_tree(node: Node)`, `child_exiting_tree(node: Node)`, `child_order_changed()`, `replacing_by(node: Node)`, `editor_description_changed(node: Node)`, `editor_state_changed()`

## `OpenXRFoveatedInsetViewport` : `SubViewport` `[instantiable]`

## `ParallaxBackground` : `CanvasLayer` `[instantiable]`

**Properties:**
- `scroll_offset`: `Vector2` = `Vector2(0, 0)`
- `scroll_base_offset`: `Vector2` = `Vector2(0, 0)`
- `scroll_base_scale`: `Vector2` = `Vector2(1, 1)`
- `scroll_limit_begin`: `Vector2` = `Vector2(0, 0)`
- `scroll_limit_end`: `Vector2` = `Vector2(0, 0)`
- `scroll_ignore_camera_zoom`: `bool` = `false`

## `Popup` : `Window` `[instantiable]`

**Signals:** `popup_hide()`

## `PopupMenu` : `Popup` `[instantiable]`

**Properties:**
- `hide_on_item_selection`: `bool` = `true`
- `hide_on_checkable_item_selection`: `bool` = `true`
- `hide_on_state_item_selection`: `bool` = `false`
- `submenu_popup_delay`: `float` = `0.2`
- `allow_search`: `bool` = `true`
- `system_menu_id`: `int enum(None:0,Application Menu:2,Window Menu:3,Help Menu:4,Dock:5)` = `0`
- `prefer_native_menu`: `bool` = `false`
- `shrink_height`: `bool` = `true`
- `shrink_width`: `bool` = `true`
- `search_bar_enabled`: `bool` = `false`
- `search_bar_min_item_count`: `int` = `0`
- `search_bar_fuzzy_search_enabled`: `bool` = `true`
- `search_bar_fuzzy_search_max_misses`: `int` = `2`
- `item_count`: `int` = `0`

**Signals:** `id_pressed(id: int)`, `id_focused(id: int)`, `index_pressed(index: int)`, `menu_changed()`

## `PopupPanel` : `Popup` `[instantiable]`

## `ResourcePreloader` : `Node` `[instantiable]`

**Signals:** `_resource_changed()`

## `ShaderGlobalsOverride` : `Node` `[instantiable]`

## `StatusIndicator` : `Node` `[instantiable]`

**Properties:**
- `tooltip`: `String` = `""`
- `icon`: `Texture2D`
- `menu`: `NodePath` = `NodePath("")`
- `visible`: `bool` = `true`

**Signals:** `pressed(mouse_button: int, mouse_position: Vector2i)`

## `SubViewport` : `Viewport` `[instantiable]`

**Properties:**
- `size`: `Vector2i` = `Vector2i(512, 512)`
- `size_2d_override`: `Vector2i` = `Vector2i(0, 0)`
- `size_2d_override_stretch`: `bool` = `false`
- `view_count`: `int` = `1`
- `render_target_clear_mode`: `int enum(Always,Never,Next Frame)` = `0`
- `render_target_update_mode`: `int enum(Disabled,Once,When Visible,When Parent Visible,Always)` = `2`

**Enums:**
- `ClearMode`: CLEAR_MODE_ALWAYS=0, CLEAR_MODE_NEVER=1, CLEAR_MODE_ONCE=2
- `UpdateMode`: UPDATE_DISABLED=0, UPDATE_ONCE=1, UPDATE_WHEN_VISIBLE=2, UPDATE_WHEN_PARENT_VISIBLE=3, UPDATE_ALWAYS=4

## `Timer` : `Node` `[instantiable]`

**Properties:**
- `process_callback`: `int enum(Physics,Idle)` = `1`
- `wait_time`: `float` = `1.0`
- `one_shot`: `bool` = `false`
- `autostart`: `bool` = `false`
- `ignore_time_scale`: `bool` = `false`

**Enums:**
- `TimerProcessCallback`: TIMER_PROCESS_PHYSICS=0, TIMER_PROCESS_IDLE=1

**Signals:** `timeout()`

## `Viewport` : `Node` `[abstract/singleton]`

**Properties:**
- `disable_3d`: `bool`
- `use_xr`: `bool`
- `own_world_3d`: `bool`
- `world_3d`: `World3D`
- `transparent_bg`: `bool`
- `handle_input_locally`: `bool`
- `snap_2d_transforms_to_pixel`: `bool`
- `snap_2d_vertices_to_pixel`: `bool`
- `msaa_2d`: `int enum(Disabled (Fastest),2× (Average),4× (Slow),8× (Slowest))`
- `msaa_3d`: `int enum(Disabled (Fastest),2× (Average),4× (Slow),8× (Slowest))`
- `screen_space_aa`: `int enum(Disabled (Fastest),FXAA (Fast),SMAA (Average))`
- `use_taa`: `bool`
- `use_debanding`: `bool`
- `use_occlusion_culling`: `bool`
- `mesh_lod_threshold`: `float`
- `debug_draw`: `int enum(Disabled,Unshaded,Lighting,Overdraw,Wireframe,Normal Buffer,VoxelGI Albedo,VoxelGI Lighting,VoxelGI Emission,Shadow Atlas,Directional Shadow Map,Scene Luminance,SSAO,SSIL,Directional Shadow Splits,Decal Atlas,SDFGI Cascades,SDFGI Probes,VoxelGI/SDFGI Buffer,Disable Mesh LOD,OmniLight3D Cluster,SpotLight3D Cluster,Decal Cluster,ReflectionProbe Cluster,Occlusion Culling Buffer,Motion Vectors,Internal Buffer,AreaLight3D Cluster,AreaLight3D Atlas)`
- `use_hdr_2d`: `bool`
- `scaling_3d_mode`: `int enum(Nearest (Fastest):5,Bilinear (Fastest):0,FSR 1.0 (Fast):1,FSR 2.2 (Slow):2,MetalFX (Spatial - Fast):3,MetalFX (Temporal - Slow):4)`
- `scaling_3d_scale`: `float`
- `texture_mipmap_bias`: `float`
- `anisotropic_filtering_level`: `int enum(Disabled (Fastest),2× (Faster),4× (Fast),8× (Average),16x (Slow))`
- `fsr_sharpness`: `float`
- `vrs_mode`: `int enum(Disabled,Texture,XR)`
- `vrs_update_mode`: `int enum(Disabled,Once,Always)`
- `vrs_texture`: `Texture2D`
- `canvas_item_default_texture_filter`: `int enum(Nearest,Linear,Linear Mipmap,Nearest Mipmap,Inherit)`
- `canvas_item_default_texture_repeat`: `int enum(Disabled,Enabled,Mirror,Inherit)`
- `audio_listener_enable_2d`: `bool`
- `audio_listener_enable_3d`: `bool`
- `physics_object_picking`: `bool`
- `physics_object_picking_sort`: `bool`
- `physics_object_picking_first_only`: `bool`
- `gui_disable_input`: `bool`
- `gui_snap_controls_to_pixels`: `bool`
- `gui_embed_subwindows`: `bool`
- `gui_drag_threshold`: `int`
- `sdf_oversize`: `int enum(100%,120%,150%,200%)`
- `sdf_scale`: `int enum(100%,50%,25%)`
- `positional_shadow_atlas_size`: `int`
- `positional_shadow_atlas_16_bits`: `bool`
- `positional_shadow_atlas_quad_0`: `int enum(Disabled,1 Shadow,4 Shadows,16 Shadows,64 Shadows,256 Shadows,1024 Shadows)`
- `positional_shadow_atlas_quad_1`: `int enum(Disabled,1 Shadow,4 Shadows,16 Shadows,64 Shadows,256 Shadows,1024 Shadows)`
- `positional_shadow_atlas_quad_2`: `int enum(Disabled,1 Shadow,4 Shadows,16 Shadows,64 Shadows,256 Shadows,1024 Shadows)`
- `positional_shadow_atlas_quad_3`: `int enum(Disabled,1 Shadow,4 Shadows,16 Shadows,64 Shadows,256 Shadows,1024 Shadows)`
- `canvas_cull_mask`: `int`
- `oversampling`: `bool`
- `oversampling_override`: `float`

**Enums:**
- `PositionalShadowAtlasQuadrantSubdiv`: SHADOW_ATLAS_QUADRANT_SUBDIV_DISABLED=0, SHADOW_ATLAS_QUADRANT_SUBDIV_1=1, SHADOW_ATLAS_QUADRANT_SUBDIV_4=2, SHADOW_ATLAS_QUADRANT_SUBDIV_16=3, SHADOW_ATLAS_QUADRANT_SUBDIV_64=4, SHADOW_ATLAS_QUADRANT_SUBDIV_256=5, SHADOW_ATLAS_QUADRANT_SUBDIV_1024=6, SHADOW_ATLAS_QUADRANT_SUBDIV_MAX=7
- `Scaling3DMode`: SCALING_3D_MODE_BILINEAR=0, SCALING_3D_MODE_FSR=1, SCALING_3D_MODE_FSR2=2, SCALING_3D_MODE_METALFX_SPATIAL=3, SCALING_3D_MODE_METALFX_TEMPORAL=4, SCALING_3D_MODE_NEAREST=5, SCALING_3D_MODE_MAX=6
- `MSAA`: MSAA_DISABLED=0, MSAA_2X=1, MSAA_4X=2, MSAA_8X=3, MSAA_MAX=4
- `AnisotropicFiltering`: ANISOTROPY_DISABLED=0, ANISOTROPY_2X=1, ANISOTROPY_4X=2, ANISOTROPY_8X=3, ANISOTROPY_16X=4, ANISOTROPY_MAX=5
- `ScreenSpaceAA`: SCREEN_SPACE_AA_DISABLED=0, SCREEN_SPACE_AA_FXAA=1, SCREEN_SPACE_AA_SMAA=2, SCREEN_SPACE_AA_MAX=3
- `RenderInfo`: RENDER_INFO_OBJECTS_IN_FRAME=0, RENDER_INFO_PRIMITIVES_IN_FRAME=1, RENDER_INFO_DRAW_CALLS_IN_FRAME=2, RENDER_INFO_MAX=3
- `RenderInfoType`: RENDER_INFO_TYPE_VISIBLE=0, RENDER_INFO_TYPE_SHADOW=1, RENDER_INFO_TYPE_CANVAS=2, RENDER_INFO_TYPE_MAX=3
- `DebugDraw`: DEBUG_DRAW_DISABLED=0, DEBUG_DRAW_UNSHADED=1, DEBUG_DRAW_LIGHTING=2, DEBUG_DRAW_OVERDRAW=3, DEBUG_DRAW_WIREFRAME=4, DEBUG_DRAW_NORMAL_BUFFER=5, DEBUG_DRAW_VOXEL_GI_ALBEDO=6, DEBUG_DRAW_VOXEL_GI_LIGHTING=7, DEBUG_DRAW_VOXEL_GI_EMISSION=8, DEBUG_DRAW_SHADOW_ATLAS=9, DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS=10, DEBUG_DRAW_SCENE_LUMINANCE=11, DEBUG_DRAW_SSAO=12, DEBUG_DRAW_SSIL=13, DEBUG_DRAW_PSSM_SPLITS=14, DEBUG_DRAW_DECAL_ATLAS=15, DEBUG_DRAW_SDFGI=16, DEBUG_DRAW_SDFGI_PROBES=17, DEBUG_DRAW_GI_BUFFER=18, DEBUG_DRAW_DISABLE_LOD=19, DEBUG_DRAW_CLUSTER_OMNI_LIGHTS=20, DEBUG_DRAW_CLUSTER_SPOT_LIGHTS=21, DEBUG_DRAW_CLUSTER_DECALS=22, DEBUG_DRAW_CLUSTER_REFLECTION_PROBES=23, DEBUG_DRAW_OCCLUDERS=24, DEBUG_DRAW_MOTION_VECTORS=25, DEBUG_DRAW_INTERNAL_BUFFER=26, DEBUG_DRAW_CLUSTER_AREA_LIGHTS=27, DEBUG_DRAW_AREA_LIGHT_ATLAS=28
- `DefaultCanvasItemTextureFilter`: DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST=0, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR=1, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS=2, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS=3, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_PARENT_NODE=4, DEFAULT_CANVAS_ITEM_TEXTURE_FILTER_MAX=5
- `DefaultCanvasItemTextureRepeat`: DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_DISABLED=0, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_ENABLED=1, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MIRROR=2, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_PARENT_NODE=3, DEFAULT_CANVAS_ITEM_TEXTURE_REPEAT_MAX=4
- `SDFOversize`: SDF_OVERSIZE_100_PERCENT=0, SDF_OVERSIZE_120_PERCENT=1, SDF_OVERSIZE_150_PERCENT=2, SDF_OVERSIZE_200_PERCENT=3, SDF_OVERSIZE_MAX=4
- `SDFScale`: SDF_SCALE_100_PERCENT=0, SDF_SCALE_50_PERCENT=1, SDF_SCALE_25_PERCENT=2, SDF_SCALE_MAX=3
- `VRSMode`: VRS_DISABLED=0, VRS_TEXTURE=1, VRS_XR=2, VRS_MAX=3
- `VRSUpdateMode`: VRS_UPDATE_DISABLED=0, VRS_UPDATE_ONCE=1, VRS_UPDATE_ALWAYS=2, VRS_UPDATE_MAX=3

**Signals:** `size_changed()`, `gui_focus_changed(node: Control)`

## `Window` : `Viewport` `[instantiable]`

**Properties:**
- `mode`: `int enum(Windowed,Minimized,Maximized,Fullscreen,Exclusive Fullscreen)` = `0`
- `title`: `String` = `""`
- `initial_position`: `int enum(Absolute,Center of Primary Screen,Center of Main Window Screen,Center of Other Screen,Center of Screen With Mouse Pointer,Center of Screen With Keyboard Focus)` = `0`
- `position`: `Vector2i` = `Vector2i(0, 0)`
- `size`: `Vector2i` = `Vector2i(100, 100)`
- `current_screen`: `int`
- `nonclient_area`: `Rect2i` = `Rect2i(0, 0, 0, 0)`
- `mouse_passthrough_polygon`: `PackedVector2Array` = `PackedVector2Array()`
- `visible`: `bool` = `true`
- `wrap_controls`: `bool` = `false`
- `transient`: `bool` = `false`
- `transient_to_focused`: `bool` = `false`
- `exclusive`: `bool` = `false`
- `unresizable`: `bool` = `false`
- `borderless`: `bool` = `false`
- `always_on_top`: `bool` = `false`
- `transparent`: `bool` = `false`
- `unfocusable`: `bool` = `false`
- `popup_window`: `bool` = `false`
- `extend_to_title`: `bool` = `false`
- `mouse_passthrough`: `bool` = `false`
- `sharp_corners`: `bool` = `false`
- `exclude_from_capture`: `bool` = `false`
- `popup_wm_hint`: `bool` = `false`
- `minimize_disabled`: `bool` = `false`
- `maximize_disabled`: `bool` = `false`
- `fullscreen_shortcut_enabled`: `bool` = `false`
- `force_native`: `bool` = `false`
- `min_size`: `Vector2i` = `Vector2i(0, 0)`
- `max_size`: `Vector2i` = `Vector2i(0, 0)`
- `keep_title_visible`: `bool` = `false`
- `content_scale_size`: `Vector2i` = `Vector2i(0, 0)`
- `content_scale_mode`: `int enum(Disabled,Canvas Items,Viewport)` = `0`
- `content_scale_aspect`: `int enum(Ignore,Keep,Keep Width,Keep Height,Expand)` = `0`
- `content_scale_stretch`: `int enum(Fractional,Integer)` = `0`
- `content_scale_factor`: `float` = `1.0`
- `hdr_output_requested`: `bool` = `false`
- `accessibility_name`: `String` = `""`
- `accessibility_description`: `String` = `""`
- `theme`: `Theme`
- `theme_type_variation`: `String` = `&""`

**Enums:**
- `Mode`: MODE_WINDOWED=0, MODE_MINIMIZED=1, MODE_MAXIMIZED=2, MODE_FULLSCREEN=3, MODE_EXCLUSIVE_FULLSCREEN=4
- `Flags`: FLAG_RESIZE_DISABLED=0, FLAG_BORDERLESS=1, FLAG_ALWAYS_ON_TOP=2, FLAG_TRANSPARENT=3, FLAG_NO_FOCUS=4, FLAG_POPUP=5, FLAG_EXTEND_TO_TITLE=6, FLAG_MOUSE_PASSTHROUGH=7, FLAG_SHARP_CORNERS=8, FLAG_EXCLUDE_FROM_CAPTURE=9, FLAG_POPUP_WM_HINT=10, FLAG_MINIMIZE_DISABLED=11, FLAG_MAXIMIZE_DISABLED=12, FLAG_MAX=13
- `ContentScaleMode`: CONTENT_SCALE_MODE_DISABLED=0, CONTENT_SCALE_MODE_CANVAS_ITEMS=1, CONTENT_SCALE_MODE_VIEWPORT=2
- `ContentScaleAspect`: CONTENT_SCALE_ASPECT_IGNORE=0, CONTENT_SCALE_ASPECT_KEEP=1, CONTENT_SCALE_ASPECT_KEEP_WIDTH=2, CONTENT_SCALE_ASPECT_KEEP_HEIGHT=3, CONTENT_SCALE_ASPECT_EXPAND=4
- `ContentScaleStretch`: CONTENT_SCALE_STRETCH_FRACTIONAL=0, CONTENT_SCALE_STRETCH_INTEGER=1
- `LayoutDirection`: LAYOUT_DIRECTION_INHERITED=0, LAYOUT_DIRECTION_APPLICATION_LOCALE=1, LAYOUT_DIRECTION_LTR=2, LAYOUT_DIRECTION_RTL=3, LAYOUT_DIRECTION_SYSTEM_LOCALE=4, LAYOUT_DIRECTION_MAX=5, LAYOUT_DIRECTION_LOCALE=1
- `WindowInitialPosition`: WINDOW_INITIAL_POSITION_ABSOLUTE=0, WINDOW_INITIAL_POSITION_CENTER_PRIMARY_SCREEN=1, WINDOW_INITIAL_POSITION_CENTER_MAIN_WINDOW_SCREEN=2, WINDOW_INITIAL_POSITION_CENTER_OTHER_SCREEN=3, WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_MOUSE_FOCUS=4, WINDOW_INITIAL_POSITION_CENTER_SCREEN_WITH_KEYBOARD_FOCUS=5

**Signals:** `window_input(event: InputEvent)`, `nonclient_window_input(event: InputEvent)`, `files_dropped(files: PackedStringArray)`, `mouse_entered()`, `mouse_exited()`, `focus_entered()`, `focus_exited()`, `close_requested()`, `go_back_requested()`, `visibility_changed()`, `about_to_popup()`, `theme_changed()`, `dpi_changed()`, `titlebar_changed()`, `title_changed()`, `output_max_linear_value_changed(output_max_linear_value: float)`

## `WorldEnvironment` : `Node` `[instantiable]`

**Properties:**
- `environment`: `Environment`
- `camera_attributes`: `CameraAttributesPractical,CameraAttributesPhysical`
- `compositor`: `Compositor`

