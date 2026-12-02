# Runtime ClassDB Reference: Engine Servers & Singletons (`servers`)

RenderingServer, RenderingDevice, PhysicsServer2D/3D, NavigationServer2D/3D, AudioServer, DisplayServer, Input, InputMap, Engine, OS, Time, ProjectSettings, Performance. (**91** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## `AccessibilityServer` : `Object` `[abstract/singleton]`

**Enums:**
- `AccessibilityRole`: ROLE_UNKNOWN=0, ROLE_DEFAULT_BUTTON=1, ROLE_AUDIO=2, ROLE_VIDEO=3, ROLE_STATIC_TEXT=4, ROLE_CONTAINER=5, ROLE_PANEL=6, ROLE_BUTTON=7, ROLE_LINK=8, ROLE_CHECK_BOX=9, ROLE_RADIO_BUTTON=10, ROLE_CHECK_BUTTON=11, ROLE_SCROLL_BAR=12, ROLE_SCROLL_VIEW=13, ROLE_SPLITTER=14, ROLE_SLIDER=15, ROLE_SPIN_BUTTON=16, ROLE_PROGRESS_INDICATOR=17, ROLE_TEXT_FIELD=18, ROLE_MULTILINE_TEXT_FIELD=19, ROLE_COLOR_PICKER=20, ROLE_TABLE=21, ROLE_CELL=22, ROLE_ROW=23, ROLE_ROW_GROUP=24, ROLE_ROW_HEADER=25, ROLE_COLUMN_HEADER=26, ROLE_TREE=27, ROLE_TREE_ITEM=28, ROLE_LIST=29, ROLE_LIST_ITEM=30, ROLE_LIST_BOX=31, ROLE_LIST_BOX_OPTION=32, ROLE_TAB_BAR=33, ROLE_TAB=34, ROLE_TAB_PANEL=35, ROLE_MENU_BAR=36, ROLE_MENU=37, ROLE_MENU_ITEM=38, ROLE_MENU_ITEM_CHECK_BOX=39, ROLE_MENU_ITEM_RADIO=40, ROLE_IMAGE=41, ROLE_WINDOW=42, ROLE_TITLE_BAR=43, ROLE_DIALOG=44, ROLE_TOOLTIP=45, ROLE_REGION=46, ROLE_TEXT_RUN=47
- `AccessibilityPopupType`: POPUP_MENU=0, POPUP_LIST=1, POPUP_TREE=2, POPUP_DIALOG=3
- `AccessibilityFlags`: FLAG_HIDDEN=0, FLAG_MULTISELECTABLE=1, FLAG_REQUIRED=2, FLAG_VISITED=3, FLAG_BUSY=4, FLAG_MODAL=5, FLAG_TOUCH_PASSTHROUGH=6, FLAG_READONLY=7, FLAG_DISABLED=8, FLAG_CLIPS_CHILDREN=9
- `AccessibilityAction`: ACTION_CLICK=0, ACTION_FOCUS=1, ACTION_BLUR=2, ACTION_COLLAPSE=3, ACTION_EXPAND=4, ACTION_DECREMENT=5, ACTION_INCREMENT=6, ACTION_HIDE_TOOLTIP=7, ACTION_SHOW_TOOLTIP=8, ACTION_SET_TEXT_SELECTION=9, ACTION_REPLACE_SELECTED_TEXT=10, ACTION_SCROLL_BACKWARD=11, ACTION_SCROLL_DOWN=12, ACTION_SCROLL_FORWARD=13, ACTION_SCROLL_LEFT=14, ACTION_SCROLL_RIGHT=15, ACTION_SCROLL_UP=16, ACTION_SCROLL_INTO_VIEW=17, ACTION_SCROLL_TO_POINT=18, ACTION_SET_SCROLL_OFFSET=19, ACTION_SET_VALUE=20, ACTION_SHOW_CONTEXT_MENU=21, ACTION_CUSTOM=22
- `AccessibilityLiveMode`: LIVE_OFF=0, LIVE_POLITE=1, LIVE_ASSERTIVE=2
- `AccessibilityScrollUnit`: SCROLL_UNIT_ITEM=0, SCROLL_UNIT_PAGE=1
- `AccessibilityScrollHint`: SCROLL_HINT_TOP_LEFT=0, SCROLL_HINT_BOTTOM_RIGHT=1, SCROLL_HINT_TOP_EDGE=2, SCROLL_HINT_BOTTOM_EDGE=3, SCROLL_HINT_LEFT_EDGE=4, SCROLL_HINT_RIGHT_EDGE=5

## `AudioServer` : `Object` `[instantiable]`

**Properties:**
- `bus_count`: `int` = `1`
- `output_device`: `String` = `"Default"`
- `input_device`: `String` = `"Default"`
- `playback_speed_scale`: `float` = `1.0`

**Enums:**
- `SpeakerMode`: SPEAKER_MODE_STEREO=0, SPEAKER_SURROUND_31=1, SPEAKER_SURROUND_51=2, SPEAKER_SURROUND_71=3
- `PlaybackType`: PLAYBACK_TYPE_DEFAULT=0, PLAYBACK_TYPE_STREAM=1, PLAYBACK_TYPE_SAMPLE=2, PLAYBACK_TYPE_MAX=3

**Signals:** `bus_layout_changed()`, `bus_renamed(bus_index: int, old_name: StringName, new_name: StringName)`

## `CameraServer` : `Object` `[instantiable]`

**Properties:**
- `monitoring_feeds`: `bool` = `false`

**Enums:**
- `FeedImage`: FEED_RGBA_IMAGE=0, FEED_YCBCR_IMAGE=0, FEED_Y_IMAGE=0, FEED_CBCR_IMAGE=1

**Signals:** `camera_feed_added(id: int)`, `camera_feed_removed(id: int)`, `camera_feeds_updated()`

## `ClassDB` : `Object` `[instantiable]`

**Enums:**
- `APIType`: API_CORE=0, API_EDITOR=1, API_EXTENSION=2, API_EDITOR_EXTENSION=3, API_NONE=4

## `DTLSServer` : `RefCounted` `[instantiable]`

## `DisplayServer` : `Object` `[abstract/singleton]`

**Enums:**
- `Feature`: FEATURE_GLOBAL_MENU=0, FEATURE_SUBWINDOWS=1, FEATURE_TOUCHSCREEN=2, FEATURE_MOUSE=3, FEATURE_MOUSE_WARP=4, FEATURE_CLIPBOARD=5, FEATURE_VIRTUAL_KEYBOARD=6, FEATURE_CURSOR_SHAPE=7, FEATURE_CUSTOM_CURSOR_SHAPE=8, FEATURE_NATIVE_DIALOG=9, FEATURE_IME=10, FEATURE_WINDOW_TRANSPARENCY=11, FEATURE_HIDPI=12, FEATURE_ICON=13, FEATURE_NATIVE_ICON=14, FEATURE_ORIENTATION=15, FEATURE_SWAP_BUFFERS=16, FEATURE_CLIPBOARD_PRIMARY=18, FEATURE_TEXT_TO_SPEECH=19, FEATURE_EXTEND_TO_TITLE=20, FEATURE_SCREEN_CAPTURE=21, FEATURE_STATUS_INDICATOR=22, FEATURE_NATIVE_HELP=23, FEATURE_NATIVE_DIALOG_INPUT=24, FEATURE_NATIVE_DIALOG_FILE=25, FEATURE_NATIVE_DIALOG_FILE_EXTRA=26, FEATURE_WINDOW_DRAG=27, FEATURE_SCREEN_EXCLUDE_FROM_CAPTURE=28, FEATURE_WINDOW_EMBEDDING=29, FEATURE_NATIVE_DIALOG_FILE_MIME=30, FEATURE_EMOJI_AND_SYMBOL_PICKER=31, FEATURE_NATIVE_COLOR_PICKER=32, FEATURE_SELF_FITTING_WINDOWS=33, FEATURE_ACCESSIBILITY_SCREEN_READER=34, FEATURE_HDR_OUTPUT=35, FEATURE_PIP_MODE=36, FEATURE_EMBEDDED=37
- `AccessibilityRole`: ROLE_UNKNOWN=0, ROLE_DEFAULT_BUTTON=1, ROLE_AUDIO=2, ROLE_VIDEO=3, ROLE_STATIC_TEXT=4, ROLE_CONTAINER=5, ROLE_PANEL=6, ROLE_BUTTON=7, ROLE_LINK=8, ROLE_CHECK_BOX=9, ROLE_RADIO_BUTTON=10, ROLE_CHECK_BUTTON=11, ROLE_SCROLL_BAR=12, ROLE_SCROLL_VIEW=13, ROLE_SPLITTER=14, ROLE_SLIDER=15, ROLE_SPIN_BUTTON=16, ROLE_PROGRESS_INDICATOR=17, ROLE_TEXT_FIELD=18, ROLE_MULTILINE_TEXT_FIELD=19, ROLE_COLOR_PICKER=20, ROLE_TABLE=21, ROLE_CELL=22, ROLE_ROW=23, ROLE_ROW_GROUP=24, ROLE_ROW_HEADER=25, ROLE_COLUMN_HEADER=26, ROLE_TREE=27, ROLE_TREE_ITEM=28, ROLE_LIST=29, ROLE_LIST_ITEM=30, ROLE_LIST_BOX=31, ROLE_LIST_BOX_OPTION=32, ROLE_TAB_BAR=33, ROLE_TAB=34, ROLE_TAB_PANEL=35, ROLE_MENU_BAR=36, ROLE_MENU=37, ROLE_MENU_ITEM=38, ROLE_MENU_ITEM_CHECK_BOX=39, ROLE_MENU_ITEM_RADIO=40, ROLE_IMAGE=41, ROLE_WINDOW=42, ROLE_TITLE_BAR=43, ROLE_DIALOG=44, ROLE_TOOLTIP=45, ROLE_REGION=46, ROLE_TEXT_RUN=47
- `AccessibilityPopupType`: POPUP_MENU=0, POPUP_LIST=1, POPUP_TREE=2, POPUP_DIALOG=3
- `AccessibilityFlags`: FLAG_HIDDEN=0, FLAG_MULTISELECTABLE=1, FLAG_REQUIRED=2, FLAG_VISITED=3, FLAG_BUSY=4, FLAG_MODAL=5, FLAG_TOUCH_PASSTHROUGH=6, FLAG_READONLY=7, FLAG_DISABLED=8, FLAG_CLIPS_CHILDREN=9
- `AccessibilityAction`: ACTION_CLICK=0, ACTION_FOCUS=1, ACTION_BLUR=2, ACTION_COLLAPSE=3, ACTION_EXPAND=4, ACTION_DECREMENT=5, ACTION_INCREMENT=6, ACTION_HIDE_TOOLTIP=7, ACTION_SHOW_TOOLTIP=8, ACTION_SET_TEXT_SELECTION=9, ACTION_REPLACE_SELECTED_TEXT=10, ACTION_SCROLL_BACKWARD=11, ACTION_SCROLL_DOWN=12, ACTION_SCROLL_FORWARD=13, ACTION_SCROLL_LEFT=14, ACTION_SCROLL_RIGHT=15, ACTION_SCROLL_UP=16, ACTION_SCROLL_INTO_VIEW=17, ACTION_SCROLL_TO_POINT=18, ACTION_SET_SCROLL_OFFSET=19, ACTION_SET_VALUE=20, ACTION_SHOW_CONTEXT_MENU=21, ACTION_CUSTOM=22
- `AccessibilityLiveMode`: LIVE_OFF=0, LIVE_POLITE=1, LIVE_ASSERTIVE=2
- `AccessibilityScrollUnit`: SCROLL_UNIT_ITEM=0, SCROLL_UNIT_PAGE=1
- `AccessibilityScrollHint`: SCROLL_HINT_TOP_LEFT=0, SCROLL_HINT_BOTTOM_RIGHT=1, SCROLL_HINT_TOP_EDGE=2, SCROLL_HINT_BOTTOM_EDGE=3, SCROLL_HINT_LEFT_EDGE=4, SCROLL_HINT_RIGHT_EDGE=5
- `MouseMode`: MOUSE_MODE_VISIBLE=0, MOUSE_MODE_HIDDEN=1, MOUSE_MODE_CAPTURED=2, MOUSE_MODE_CONFINED=3, MOUSE_MODE_CONFINED_HIDDEN=4, MOUSE_MODE_MAX=5
- `ScreenOrientation`: SCREEN_LANDSCAPE=0, SCREEN_PORTRAIT=1, SCREEN_REVERSE_LANDSCAPE=2, SCREEN_REVERSE_PORTRAIT=3, SCREEN_SENSOR_LANDSCAPE=4, SCREEN_SENSOR_PORTRAIT=5, SCREEN_SENSOR=6
- `SensorOrientation`: SENSOR_ORIENTATION_UNDEFINED=0, SENSOR_ORIENTATION_PORTRAIT=1, SENSOR_ORIENTATION_LANDSCAPE=2
- `VirtualKeyboardType`: KEYBOARD_TYPE_DEFAULT=0, KEYBOARD_TYPE_MULTILINE=1, KEYBOARD_TYPE_NUMBER=2, KEYBOARD_TYPE_NUMBER_DECIMAL=3, KEYBOARD_TYPE_PHONE=4, KEYBOARD_TYPE_EMAIL_ADDRESS=5, KEYBOARD_TYPE_PASSWORD=6, KEYBOARD_TYPE_URL=7
- `CursorShape`: CURSOR_ARROW=0, CURSOR_IBEAM=1, CURSOR_POINTING_HAND=2, CURSOR_CROSS=3, CURSOR_WAIT=4, CURSOR_BUSY=5, CURSOR_DRAG=6, CURSOR_CAN_DROP=7, CURSOR_FORBIDDEN=8, CURSOR_VSIZE=9, CURSOR_HSIZE=10, CURSOR_BDIAGSIZE=11, CURSOR_FDIAGSIZE=12, CURSOR_MOVE=13, CURSOR_VSPLIT=14, CURSOR_HSPLIT=15, CURSOR_HELP=16, CURSOR_MAX=17
- `FileDialogMode`: FILE_DIALOG_MODE_OPEN_FILE=0, FILE_DIALOG_MODE_OPEN_FILES=1, FILE_DIALOG_MODE_OPEN_DIR=2, FILE_DIALOG_MODE_OPEN_ANY=3, FILE_DIALOG_MODE_SAVE_FILE=4
- `WindowMode`: WINDOW_MODE_WINDOWED=0, WINDOW_MODE_MINIMIZED=1, WINDOW_MODE_MAXIMIZED=2, WINDOW_MODE_FULLSCREEN=3, WINDOW_MODE_EXCLUSIVE_FULLSCREEN=4
- `ProgressState`: PROGRESS_STATE_NOPROGRESS=0, PROGRESS_STATE_INDETERMINATE=1, PROGRESS_STATE_NORMAL=2, PROGRESS_STATE_ERROR=3, PROGRESS_STATE_PAUSED=4
- `WindowFlags`: WINDOW_FLAG_RESIZE_DISABLED=0, WINDOW_FLAG_BORDERLESS=1, WINDOW_FLAG_ALWAYS_ON_TOP=2, WINDOW_FLAG_TRANSPARENT=3, WINDOW_FLAG_NO_FOCUS=4, WINDOW_FLAG_POPUP=5, WINDOW_FLAG_EXTEND_TO_TITLE=6, WINDOW_FLAG_MOUSE_PASSTHROUGH=7, WINDOW_FLAG_SHARP_CORNERS=8, WINDOW_FLAG_EXCLUDE_FROM_CAPTURE=9, WINDOW_FLAG_POPUP_WM_HINT=10, WINDOW_FLAG_MINIMIZE_DISABLED=11, WINDOW_FLAG_MAXIMIZE_DISABLED=12, WINDOW_FLAG_MAX=13
- `WindowEvent`: WINDOW_EVENT_MOUSE_ENTER=0, WINDOW_EVENT_MOUSE_EXIT=1, WINDOW_EVENT_FOCUS_IN=2, WINDOW_EVENT_FOCUS_OUT=3, WINDOW_EVENT_CLOSE_REQUEST=4, WINDOW_EVENT_GO_BACK_REQUEST=5, WINDOW_EVENT_DPI_CHANGE=6, WINDOW_EVENT_TITLEBAR_CHANGE=7, WINDOW_EVENT_FORCE_CLOSE=8, WINDOW_EVENT_OUTPUT_MAX_LINEAR_VALUE_CHANGED=9
- `WindowResizeEdge`: WINDOW_EDGE_TOP_LEFT=0, WINDOW_EDGE_TOP=1, WINDOW_EDGE_TOP_RIGHT=2, WINDOW_EDGE_LEFT=3, WINDOW_EDGE_RIGHT=4, WINDOW_EDGE_BOTTOM_LEFT=5, WINDOW_EDGE_BOTTOM=6, WINDOW_EDGE_BOTTOM_RIGHT=7, WINDOW_EDGE_MAX=8
- `NotificationStatus`: NOTIFICATION_ACTIVATED=0, NOTIFICATION_DISMISSED=1, NOTIFICATION_FAILED=2
- `VSyncMode`: VSYNC_DISABLED=0, VSYNC_ENABLED=1, VSYNC_ADAPTIVE=2, VSYNC_MAILBOX=3
- `HandleType`: DISPLAY_HANDLE=0, WINDOW_HANDLE=1, WINDOW_VIEW=2, OPENGL_CONTEXT=3, EGL_DISPLAY=4, EGL_CONFIG=5, GLX_VISUALID=6, GLX_FBCONFIG=7
- `TTSUtteranceEvent`: TTS_UTTERANCE_STARTED=0, TTS_UTTERANCE_ENDED=1, TTS_UTTERANCE_CANCELED=2, TTS_UTTERANCE_BOUNDARY=3

**Signals:** `orientation_changed(orientation: int)`

## `Engine` : `Object` `[instantiable]`

**Properties:**
- `print_error_messages`: `bool` = `true`
- `print_to_stdout`: `bool` = `true`
- `physics_ticks_per_second`: `int` = `60`
- `max_physics_steps_per_frame`: `int` = `8`
- `max_fps`: `int` = `0`
- `time_scale`: `float` = `1.0`
- `physics_jitter_fix`: `float` = `0.5`

## `EngineDebugger` : `Object` `[instantiable]`

## `GDExtensionManager` : `Object` `[abstract/singleton]`

**Enums:**
- `LoadStatus`: LOAD_STATUS_OK=0, LOAD_STATUS_FAILED=1, LOAD_STATUS_ALREADY_LOADED=2, LOAD_STATUS_NOT_LOADED=3, LOAD_STATUS_NEEDS_RESTART=4

**Signals:** `extensions_reloaded()`, `extension_loaded(extension: GDExtension)`, `extension_unloading(extension: GDExtension)`

## `Geometry2D` : `Object` `[instantiable]`

**Enums:**
- `PolyBooleanOperation`: OPERATION_UNION=0, OPERATION_DIFFERENCE=1, OPERATION_INTERSECTION=2, OPERATION_XOR=3
- `PolyJoinType`: JOIN_SQUARE=0, JOIN_ROUND=1, JOIN_MITER=2
- `PolyEndType`: END_POLYGON=0, END_JOINED=1, END_BUTT=2, END_SQUARE=3, END_ROUND=4

## `Geometry3D` : `Object` `[instantiable]`

## `IP` : `Object` `[abstract/singleton]`

**Enums:**
- `ResolverStatus`: RESOLVER_STATUS_NONE=0, RESOLVER_STATUS_WAITING=1, RESOLVER_STATUS_DONE=2, RESOLVER_STATUS_ERROR=3
- `Type`: TYPE_NONE=0, TYPE_IPV4=1, TYPE_IPV6=2, TYPE_ANY=3

## `Input` : `Object` `[abstract/singleton]`

**Properties:**
- `mouse_mode`: `int`
- `use_accumulated_input`: `bool`
- `emulate_mouse_from_touch`: `bool`
- `emulate_touch_from_mouse`: `bool`
- `ignore_joypad_on_unfocused_application`: `bool`

**Enums:**
- `MouseMode`: MOUSE_MODE_VISIBLE=0, MOUSE_MODE_HIDDEN=1, MOUSE_MODE_CAPTURED=2, MOUSE_MODE_CONFINED=3, MOUSE_MODE_CONFINED_HIDDEN=4, MOUSE_MODE_MAX=5
- `CursorShape`: CURSOR_ARROW=0, CURSOR_IBEAM=1, CURSOR_POINTING_HAND=2, CURSOR_CROSS=3, CURSOR_WAIT=4, CURSOR_BUSY=5, CURSOR_DRAG=6, CURSOR_CAN_DROP=7, CURSOR_FORBIDDEN=8, CURSOR_VSIZE=9, CURSOR_HSIZE=10, CURSOR_BDIAGSIZE=11, CURSOR_FDIAGSIZE=12, CURSOR_MOVE=13, CURSOR_VSPLIT=14, CURSOR_HSPLIT=15, CURSOR_HELP=16

**Signals:** `joy_connection_changed(device: int, connected: bool)`

## `InputMap` : `Object` `[instantiable]`

**Signals:** `project_settings_loaded()`

## `JavaClassWrapper` : `Object` `[instantiable]`

## `JavaScriptBridge` : `Object` `[abstract/singleton]`

**Signals:** `pwa_update_available()`

## `Marshalls` : `Object` `[instantiable]`

## `NativeMenu` : `Object` `[instantiable]`

**Enums:**
- `Feature`: FEATURE_GLOBAL_MENU=0, FEATURE_POPUP_MENU=1, FEATURE_OPEN_CLOSE_CALLBACK=2, FEATURE_HOVER_CALLBACK=3, FEATURE_KEY_CALLBACK=4
- `SystemMenus`: INVALID_MENU_ID=0, MAIN_MENU_ID=1, APPLICATION_MENU_ID=2, WINDOW_MENU_ID=3, HELP_MENU_ID=4, DOCK_MENU_ID=5

## `NavigationMeshGenerator` : `Object` `[instantiable]`

## `NavigationServer2D` : `Object` `[abstract/singleton]`

**Enums:**
- `ProcessInfo`: INFO_ACTIVE_MAPS=0, INFO_REGION_COUNT=1, INFO_AGENT_COUNT=2, INFO_LINK_COUNT=3, INFO_POLYGON_COUNT=4, INFO_EDGE_COUNT=5, INFO_EDGE_MERGE_COUNT=6, INFO_EDGE_CONNECTION_COUNT=7, INFO_EDGE_FREE_COUNT=8, INFO_OBSTACLE_COUNT=9

**Signals:** `map_changed(map: RID)`, `navigation_debug_changed()`, `avoidance_debug_changed()`

## `NavigationServer2DManager` : `Object` `[instantiable]`

## `NavigationServer3D` : `Object` `[abstract/singleton]`

**Enums:**
- `ProcessInfo`: INFO_ACTIVE_MAPS=0, INFO_REGION_COUNT=1, INFO_AGENT_COUNT=2, INFO_LINK_COUNT=3, INFO_POLYGON_COUNT=4, INFO_EDGE_COUNT=5, INFO_EDGE_MERGE_COUNT=6, INFO_EDGE_CONNECTION_COUNT=7, INFO_EDGE_FREE_COUNT=8, INFO_OBSTACLE_COUNT=9

**Signals:** `map_changed(map: RID)`, `navigation_debug_changed()`, `avoidance_debug_changed()`

## `NavigationServer3DManager` : `Object` `[instantiable]`

## `OS` : `Object` `[instantiable]`

**Properties:**
- `low_processor_usage_mode`: `bool` = `false`
- `low_processor_usage_mode_sleep_usec`: `int` = `6900`
- `delta_smoothing`: `bool` = `true`

**Enums:**
- `RenderingDriver`: RENDERING_DRIVER_VULKAN=0, RENDERING_DRIVER_OPENGL3=1, RENDERING_DRIVER_D3D12=2, RENDERING_DRIVER_METAL=3
- `SystemDir`: SYSTEM_DIR_DESKTOP=0, SYSTEM_DIR_DCIM=1, SYSTEM_DIR_DOCUMENTS=2, SYSTEM_DIR_DOWNLOADS=3, SYSTEM_DIR_MOVIES=4, SYSTEM_DIR_MUSIC=5, SYSTEM_DIR_PICTURES=6, SYSTEM_DIR_RINGTONES=7
- `StdHandleType`: STD_HANDLE_INVALID=0, STD_HANDLE_CONSOLE=1, STD_HANDLE_FILE=2, STD_HANDLE_PIPE=3, STD_HANDLE_UNKNOWN=4

## `Performance` : `Object` `[instantiable]`

**Enums:**
- `Monitor`: TIME_FPS=0, TIME_PROCESS=1, TIME_PHYSICS_PROCESS=2, TIME_NAVIGATION_PROCESS=3, MEMORY_STATIC=4, MEMORY_STATIC_MAX=5, MEMORY_MESSAGE_BUFFER_MAX=6, OBJECT_COUNT=7, OBJECT_RESOURCE_COUNT=8, OBJECT_NODE_COUNT=9, OBJECT_ORPHAN_NODE_COUNT=10, RENDER_TOTAL_OBJECTS_IN_FRAME=11, RENDER_TOTAL_PRIMITIVES_IN_FRAME=12, RENDER_TOTAL_DRAW_CALLS_IN_FRAME=13, RENDER_VIDEO_MEM_USED=14, RENDER_TEXTURE_MEM_USED=15, RENDER_BUFFER_MEM_USED=16, PHYSICS_2D_ACTIVE_OBJECTS=17, PHYSICS_2D_COLLISION_PAIRS=18, PHYSICS_2D_ISLAND_COUNT=19, PHYSICS_3D_ACTIVE_OBJECTS=20, PHYSICS_3D_COLLISION_PAIRS=21, PHYSICS_3D_ISLAND_COUNT=22, AUDIO_OUTPUT_LATENCY=23, NAVIGATION_ACTIVE_MAPS=24, NAVIGATION_REGION_COUNT=25, NAVIGATION_AGENT_COUNT=26, NAVIGATION_LINK_COUNT=27, NAVIGATION_POLYGON_COUNT=28, NAVIGATION_EDGE_COUNT=29, NAVIGATION_EDGE_MERGE_COUNT=30, NAVIGATION_EDGE_CONNECTION_COUNT=31, NAVIGATION_EDGE_FREE_COUNT=32, NAVIGATION_OBSTACLE_COUNT=33, PIPELINE_COMPILATIONS_CANVAS=34, PIPELINE_COMPILATIONS_MESH=35, PIPELINE_COMPILATIONS_SURFACE=36, PIPELINE_COMPILATIONS_DRAW=37, PIPELINE_COMPILATIONS_SPECIALIZATION=38, NAVIGATION_2D_ACTIVE_MAPS=39, NAVIGATION_2D_REGION_COUNT=40, NAVIGATION_2D_AGENT_COUNT=41, NAVIGATION_2D_LINK_COUNT=42, NAVIGATION_2D_POLYGON_COUNT=43, NAVIGATION_2D_EDGE_COUNT=44, NAVIGATION_2D_EDGE_MERGE_COUNT=45, NAVIGATION_2D_EDGE_CONNECTION_COUNT=46, NAVIGATION_2D_EDGE_FREE_COUNT=47, NAVIGATION_2D_OBSTACLE_COUNT=48, NAVIGATION_3D_ACTIVE_MAPS=49, NAVIGATION_3D_REGION_COUNT=50, NAVIGATION_3D_AGENT_COUNT=51, NAVIGATION_3D_LINK_COUNT=52, NAVIGATION_3D_POLYGON_COUNT=53, NAVIGATION_3D_EDGE_COUNT=54, NAVIGATION_3D_EDGE_MERGE_COUNT=55, NAVIGATION_3D_EDGE_CONNECTION_COUNT=56, NAVIGATION_3D_EDGE_FREE_COUNT=57, NAVIGATION_3D_OBSTACLE_COUNT=58, RENDER_STREAMING_TEXTURE_MEM_USED=59, MONITOR_MAX=60
- `MonitorType`: MONITOR_TYPE_QUANTITY=0, MONITOR_TYPE_MEMORY=1, MONITOR_TYPE_TIME=2, MONITOR_TYPE_PERCENTAGE=3

## `PhysicsDirectBodyState2D` : `Object` `[abstract/singleton]`

**Properties:**
- `step`: `float`
- `inverse_mass`: `float`
- `inverse_inertia`: `float`
- `total_angular_damp`: `float`
- `total_linear_damp`: `float`
- `total_gravity`: `Vector2`
- `center_of_mass`: `Vector2`
- `center_of_mass_local`: `Vector2`
- `angular_velocity`: `float`
- `linear_velocity`: `Vector2`
- `sleeping`: `bool`
- `collision_layer`: `int`
- `collision_mask`: `int`
- `transform`: `Transform2D`

## `PhysicsDirectBodyState2DExtension` : `PhysicsDirectBodyState2D` `[instantiable]`

## `PhysicsDirectBodyState3D` : `Object` `[abstract/singleton]`

**Properties:**
- `step`: `float`
- `inverse_mass`: `float`
- `total_angular_damp`: `float`
- `total_linear_damp`: `float`
- `inverse_inertia`: `Vector3`
- `inverse_inertia_tensor`: `Basis`
- `total_gravity`: `Vector3`
- `center_of_mass`: `Vector3`
- `center_of_mass_local`: `Vector3`
- `principal_inertia_axes`: `Basis`
- `angular_velocity`: `Vector3`
- `linear_velocity`: `Vector3`
- `sleeping`: `bool`
- `collision_layer`: `int`
- `collision_mask`: `int`
- `transform`: `Transform3D`

## `PhysicsDirectBodyState3DExtension` : `PhysicsDirectBodyState3D` `[instantiable]`

## `PhysicsDirectSpaceState2D` : `Object` `[abstract/singleton]`

## `PhysicsDirectSpaceState2DExtension` : `PhysicsDirectSpaceState2D` `[instantiable]`

## `PhysicsDirectSpaceState3D` : `Object` `[abstract/singleton]`

## `PhysicsDirectSpaceState3DExtension` : `PhysicsDirectSpaceState3D` `[instantiable]`

## `PhysicsPointQueryParameters2D` : `RefCounted` `[instantiable]`

**Properties:**
- `position`: `Vector2` = `Vector2(0, 0)`
- `canvas_instance_id`: `int` = `0`
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`

## `PhysicsPointQueryParameters3D` : `RefCounted` `[instantiable]`

**Properties:**
- `position`: `Vector3` = `Vector3(0, 0, 0)`
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`

## `PhysicsRayQueryParameters2D` : `RefCounted` `[instantiable]`

**Properties:**
- `from`: `Vector2` = `Vector2(0, 0)`
- `to`: `Vector2` = `Vector2(0, 0)`
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`
- `hit_from_inside`: `bool` = `false`

## `PhysicsRayQueryParameters3D` : `RefCounted` `[instantiable]`

**Properties:**
- `from`: `Vector3` = `Vector3(0, 0, 0)`
- `to`: `Vector3` = `Vector3(0, 0, 0)`
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`
- `hit_from_inside`: `bool` = `false`
- `hit_back_faces`: `bool` = `true`

## `PhysicsServer2D` : `Object` `[abstract/singleton]`

**Enums:**
- `SpaceParameter`: SPACE_PARAM_CONTACT_RECYCLE_RADIUS=0, SPACE_PARAM_CONTACT_MAX_SEPARATION=1, SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION=2, SPACE_PARAM_CONTACT_DEFAULT_BIAS=3, SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD=4, SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD=5, SPACE_PARAM_BODY_TIME_TO_SLEEP=6, SPACE_PARAM_CONSTRAINT_DEFAULT_BIAS=7, SPACE_PARAM_SOLVER_ITERATIONS=8
- `ShapeType`: SHAPE_WORLD_BOUNDARY=0, SHAPE_SEPARATION_RAY=1, SHAPE_SEGMENT=2, SHAPE_CIRCLE=3, SHAPE_RECTANGLE=4, SHAPE_CAPSULE=5, SHAPE_CONVEX_POLYGON=6, SHAPE_CONCAVE_POLYGON=7, SHAPE_CUSTOM=8
- `AreaParameter`: AREA_PARAM_GRAVITY_OVERRIDE_MODE=0, AREA_PARAM_GRAVITY=1, AREA_PARAM_GRAVITY_VECTOR=2, AREA_PARAM_GRAVITY_IS_POINT=3, AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE=4, AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE=5, AREA_PARAM_LINEAR_DAMP=6, AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE=7, AREA_PARAM_ANGULAR_DAMP=8, AREA_PARAM_PRIORITY=9
- `AreaSpaceOverrideMode`: AREA_SPACE_OVERRIDE_DISABLED=0, AREA_SPACE_OVERRIDE_COMBINE=1, AREA_SPACE_OVERRIDE_COMBINE_REPLACE=2, AREA_SPACE_OVERRIDE_REPLACE=3, AREA_SPACE_OVERRIDE_REPLACE_COMBINE=4
- `BodyMode`: BODY_MODE_STATIC=0, BODY_MODE_KINEMATIC=1, BODY_MODE_RIGID=2, BODY_MODE_RIGID_LINEAR=3
- `BodyParameter`: BODY_PARAM_BOUNCE=0, BODY_PARAM_FRICTION=1, BODY_PARAM_MASS=2, BODY_PARAM_INERTIA=3, BODY_PARAM_CENTER_OF_MASS=4, BODY_PARAM_GRAVITY_SCALE=5, BODY_PARAM_LINEAR_DAMP_MODE=6, BODY_PARAM_ANGULAR_DAMP_MODE=7, BODY_PARAM_LINEAR_DAMP=8, BODY_PARAM_ANGULAR_DAMP=9, BODY_PARAM_MAX=10
- `BodyDampMode`: BODY_DAMP_MODE_COMBINE=0, BODY_DAMP_MODE_REPLACE=1
- `BodyState`: BODY_STATE_TRANSFORM=0, BODY_STATE_LINEAR_VELOCITY=1, BODY_STATE_ANGULAR_VELOCITY=2, BODY_STATE_SLEEPING=3, BODY_STATE_CAN_SLEEP=4
- `JointType`: JOINT_TYPE_PIN=0, JOINT_TYPE_GROOVE=1, JOINT_TYPE_DAMPED_SPRING=2, JOINT_TYPE_MAX=3
- `JointParam`: JOINT_PARAM_BIAS=0, JOINT_PARAM_MAX_BIAS=1, JOINT_PARAM_MAX_FORCE=2
- `PinJointParam`: PIN_JOINT_SOFTNESS=0, PIN_JOINT_LIMIT_UPPER=1, PIN_JOINT_LIMIT_LOWER=2, PIN_JOINT_MOTOR_TARGET_VELOCITY=3
- `PinJointFlag`: PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED=0, PIN_JOINT_FLAG_MOTOR_ENABLED=1
- `DampedSpringParam`: DAMPED_SPRING_REST_LENGTH=0, DAMPED_SPRING_STIFFNESS=1, DAMPED_SPRING_DAMPING=2
- `CCDMode`: CCD_MODE_DISABLED=0, CCD_MODE_CAST_RAY=1, CCD_MODE_CAST_SHAPE=2
- `AreaBodyStatus`: AREA_BODY_ADDED=0, AREA_BODY_REMOVED=1
- `ProcessInfo`: INFO_ACTIVE_OBJECTS=0, INFO_COLLISION_PAIRS=1, INFO_ISLAND_COUNT=2

**Signals:** `_debug_changed()`

## `PhysicsServer2DExtension` : `PhysicsServer2D` `[instantiable]`

## `PhysicsServer2DManager` : `Object` `[instantiable]`

## `PhysicsServer3D` : `Object` `[abstract/singleton]`

**Enums:**
- `JointType`: JOINT_TYPE_PIN=0, JOINT_TYPE_HINGE=1, JOINT_TYPE_SLIDER=2, JOINT_TYPE_CONE_TWIST=3, JOINT_TYPE_6DOF=4, JOINT_TYPE_MAX=5
- `PinJointParam`: PIN_JOINT_BIAS=0, PIN_JOINT_DAMPING=1, PIN_JOINT_IMPULSE_CLAMP=2
- `HingeJointParam`: HINGE_JOINT_BIAS=0, HINGE_JOINT_LIMIT_UPPER=1, HINGE_JOINT_LIMIT_LOWER=2, HINGE_JOINT_LIMIT_BIAS=3, HINGE_JOINT_LIMIT_SOFTNESS=4, HINGE_JOINT_LIMIT_RELAXATION=5, HINGE_JOINT_MOTOR_TARGET_VELOCITY=6, HINGE_JOINT_MOTOR_MAX_IMPULSE=7
- `HingeJointFlag`: HINGE_JOINT_FLAG_USE_LIMIT=0, HINGE_JOINT_FLAG_ENABLE_MOTOR=1
- `SliderJointParam`: SLIDER_JOINT_LINEAR_LIMIT_UPPER=0, SLIDER_JOINT_LINEAR_LIMIT_LOWER=1, SLIDER_JOINT_LINEAR_LIMIT_SOFTNESS=2, SLIDER_JOINT_LINEAR_LIMIT_RESTITUTION=3, SLIDER_JOINT_LINEAR_LIMIT_DAMPING=4, SLIDER_JOINT_LINEAR_MOTION_SOFTNESS=5, SLIDER_JOINT_LINEAR_MOTION_RESTITUTION=6, SLIDER_JOINT_LINEAR_MOTION_DAMPING=7, SLIDER_JOINT_LINEAR_ORTHOGONAL_SOFTNESS=8, SLIDER_JOINT_LINEAR_ORTHOGONAL_RESTITUTION=9, SLIDER_JOINT_LINEAR_ORTHOGONAL_DAMPING=10, SLIDER_JOINT_ANGULAR_LIMIT_UPPER=11, SLIDER_JOINT_ANGULAR_LIMIT_LOWER=12, SLIDER_JOINT_ANGULAR_LIMIT_SOFTNESS=13, SLIDER_JOINT_ANGULAR_LIMIT_RESTITUTION=14, SLIDER_JOINT_ANGULAR_LIMIT_DAMPING=15, SLIDER_JOINT_ANGULAR_MOTION_SOFTNESS=16, SLIDER_JOINT_ANGULAR_MOTION_RESTITUTION=17, SLIDER_JOINT_ANGULAR_MOTION_DAMPING=18, SLIDER_JOINT_ANGULAR_ORTHOGONAL_SOFTNESS=19, SLIDER_JOINT_ANGULAR_ORTHOGONAL_RESTITUTION=20, SLIDER_JOINT_ANGULAR_ORTHOGONAL_DAMPING=21, SLIDER_JOINT_MAX=22
- `ConeTwistJointParam`: CONE_TWIST_JOINT_SWING_SPAN=0, CONE_TWIST_JOINT_TWIST_SPAN=1, CONE_TWIST_JOINT_BIAS=2, CONE_TWIST_JOINT_SOFTNESS=3, CONE_TWIST_JOINT_RELAXATION=4
- `G6DOFJointAxisParam`: G6DOF_JOINT_LINEAR_LOWER_LIMIT=0, G6DOF_JOINT_LINEAR_UPPER_LIMIT=1, G6DOF_JOINT_LINEAR_LIMIT_SOFTNESS=2, G6DOF_JOINT_LINEAR_RESTITUTION=3, G6DOF_JOINT_LINEAR_DAMPING=4, G6DOF_JOINT_LINEAR_MOTOR_TARGET_VELOCITY=5, G6DOF_JOINT_LINEAR_MOTOR_FORCE_LIMIT=6, G6DOF_JOINT_LINEAR_SPRING_STIFFNESS=7, G6DOF_JOINT_LINEAR_SPRING_DAMPING=8, G6DOF_JOINT_LINEAR_SPRING_EQUILIBRIUM_POINT=9, G6DOF_JOINT_ANGULAR_LOWER_LIMIT=10, G6DOF_JOINT_ANGULAR_UPPER_LIMIT=11, G6DOF_JOINT_ANGULAR_LIMIT_SOFTNESS=12, G6DOF_JOINT_ANGULAR_DAMPING=13, G6DOF_JOINT_ANGULAR_RESTITUTION=14, G6DOF_JOINT_ANGULAR_FORCE_LIMIT=15, G6DOF_JOINT_ANGULAR_ERP=16, G6DOF_JOINT_ANGULAR_MOTOR_TARGET_VELOCITY=17, G6DOF_JOINT_ANGULAR_MOTOR_FORCE_LIMIT=18, G6DOF_JOINT_ANGULAR_SPRING_STIFFNESS=19, G6DOF_JOINT_ANGULAR_SPRING_DAMPING=20, G6DOF_JOINT_ANGULAR_SPRING_EQUILIBRIUM_POINT=21, G6DOF_JOINT_LINEAR_DRIVE_FORCE_LIMIT=22, G6DOF_JOINT_ANGULAR_DRIVE_TORQUE_LIMIT=23, G6DOF_JOINT_MAX=24
- `G6DOFJointAxisFlag`: G6DOF_JOINT_FLAG_ENABLE_LINEAR_LIMIT=0, G6DOF_JOINT_FLAG_ENABLE_ANGULAR_LIMIT=1, G6DOF_JOINT_FLAG_ENABLE_ANGULAR_SPRING=2, G6DOF_JOINT_FLAG_ENABLE_LINEAR_SPRING=3, G6DOF_JOINT_FLAG_ENABLE_ANGULAR_MOTOR=4, G6DOF_JOINT_FLAG_ENABLE_MOTOR=4, G6DOF_JOINT_FLAG_ENABLE_LINEAR_MOTOR=5, G6DOF_JOINT_FLAG_MAX=6
- `ShapeType`: SHAPE_WORLD_BOUNDARY=0, SHAPE_SEPARATION_RAY=1, SHAPE_SPHERE=2, SHAPE_BOX=3, SHAPE_CAPSULE=4, SHAPE_CYLINDER=5, SHAPE_CONVEX_POLYGON=6, SHAPE_CONCAVE_POLYGON=7, SHAPE_HEIGHTMAP=8, SHAPE_SOFT_BODY=9, SHAPE_CUSTOM=10
- `AreaParameter`: AREA_PARAM_GRAVITY_OVERRIDE_MODE=0, AREA_PARAM_GRAVITY=1, AREA_PARAM_GRAVITY_VECTOR=2, AREA_PARAM_GRAVITY_IS_POINT=3, AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE=4, AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE=5, AREA_PARAM_LINEAR_DAMP=6, AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE=7, AREA_PARAM_ANGULAR_DAMP=8, AREA_PARAM_PRIORITY=9, AREA_PARAM_WIND_FORCE_MAGNITUDE=10, AREA_PARAM_WIND_SOURCE=11, AREA_PARAM_WIND_DIRECTION=12, AREA_PARAM_WIND_ATTENUATION_FACTOR=13
- `AreaSpaceOverrideMode`: AREA_SPACE_OVERRIDE_DISABLED=0, AREA_SPACE_OVERRIDE_COMBINE=1, AREA_SPACE_OVERRIDE_COMBINE_REPLACE=2, AREA_SPACE_OVERRIDE_REPLACE=3, AREA_SPACE_OVERRIDE_REPLACE_COMBINE=4
- `BodyMode`: BODY_MODE_STATIC=0, BODY_MODE_KINEMATIC=1, BODY_MODE_RIGID=2, BODY_MODE_RIGID_LINEAR=3
- `BodyParameter`: BODY_PARAM_BOUNCE=0, BODY_PARAM_FRICTION=1, BODY_PARAM_MASS=2, BODY_PARAM_INERTIA=3, BODY_PARAM_CENTER_OF_MASS=4, BODY_PARAM_GRAVITY_SCALE=5, BODY_PARAM_LINEAR_DAMP_MODE=6, BODY_PARAM_ANGULAR_DAMP_MODE=7, BODY_PARAM_LINEAR_DAMP=8, BODY_PARAM_ANGULAR_DAMP=9, BODY_PARAM_MAX=10
- `BodyDampMode`: BODY_DAMP_MODE_COMBINE=0, BODY_DAMP_MODE_REPLACE=1
- `BodyState`: BODY_STATE_TRANSFORM=0, BODY_STATE_LINEAR_VELOCITY=1, BODY_STATE_ANGULAR_VELOCITY=2, BODY_STATE_SLEEPING=3, BODY_STATE_CAN_SLEEP=4
- `AreaBodyStatus`: AREA_BODY_ADDED=0, AREA_BODY_REMOVED=1
- `ProcessInfo`: INFO_ACTIVE_OBJECTS=0, INFO_COLLISION_PAIRS=1, INFO_ISLAND_COUNT=2
- `SpaceParameter`: SPACE_PARAM_CONTACT_RECYCLE_RADIUS=0, SPACE_PARAM_CONTACT_MAX_SEPARATION=1, SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION=2, SPACE_PARAM_CONTACT_DEFAULT_BIAS=3, SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD=4, SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD=5, SPACE_PARAM_BODY_TIME_TO_SLEEP=6, SPACE_PARAM_SOLVER_ITERATIONS=7
- `BodyAxis`: BODY_AXIS_LINEAR_X=1, BODY_AXIS_LINEAR_Y=2, BODY_AXIS_LINEAR_Z=4, BODY_AXIS_ANGULAR_X=8, BODY_AXIS_ANGULAR_Y=16, BODY_AXIS_ANGULAR_Z=32

**Signals:** `_debug_changed()`

## `PhysicsServer3DExtension` : `PhysicsServer3D` `[instantiable]`

## `PhysicsServer3DManager` : `Object` `[instantiable]`

## `PhysicsServer3DRenderingServerHandler` : `Object` `[instantiable]`

## `PhysicsShapeQueryParameters2D` : `RefCounted` `[instantiable]`

**Properties:**
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `margin`: `float` = `0.0`
- `motion`: `Vector2` = `Vector2(0, 0)`
- `shape`: `Shape2D`
- `shape_rid`: `RID` = `RID()`
- `transform`: `Transform2D` = `Transform2D(1, 0, 0, 1, 0, 0)`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`

## `PhysicsShapeQueryParameters3D` : `RefCounted` `[instantiable]`

**Properties:**
- `collision_mask`: `int` = `4294967295`
- `exclude`: `Array` = `[]`
- `margin`: `float` = `0.0`
- `motion`: `Vector3` = `Vector3(0, 0, 0)`
- `shape`: `Shape3D`
- `shape_rid`: `RID` = `RID()`
- `transform`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `collide_with_bodies`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`

## `PhysicsTestMotionParameters2D` : `RefCounted` `[instantiable]`

**Properties:**
- `from`: `Transform2D` = `Transform2D(1, 0, 0, 1, 0, 0)`
- `motion`: `Vector2` = `Vector2(0, 0)`
- `margin`: `float` = `0.08`
- `collide_separation_ray`: `bool` = `false`
- `exclude_bodies`: `Array` = `[]`
- `exclude_objects`: `Array` = `[]`
- `recovery_as_collision`: `bool` = `false`

## `PhysicsTestMotionParameters3D` : `RefCounted` `[instantiable]`

**Properties:**
- `from`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `motion`: `Vector3` = `Vector3(0, 0, 0)`
- `margin`: `float` = `0.001`
- `max_collisions`: `int` = `1`
- `collide_separation_ray`: `bool` = `false`
- `exclude_bodies`: `Array` = `[]`
- `exclude_objects`: `Array` = `[]`
- `recovery_as_collision`: `bool` = `false`

## `PhysicsTestMotionResult2D` : `RefCounted` `[instantiable]`

## `PhysicsTestMotionResult3D` : `RefCounted` `[instantiable]`

## `ProjectSettings` : `Object` `[instantiable]`

**Signals:** `settings_changed()`

## `RDAccelerationStructureGeometry` : `RefCounted` `[instantiable]`

**Properties:**
- `flags`: `int` = `0`
- `vertex_buffer`: `RID` = `RID()`
- `vertex_offset`: `int` = `0`
- `vertex_stride`: `int` = `0`
- `vertex_count`: `int` = `0`
- `vertex_format`: `int` = `232`
- `index_buffer`: `RID` = `RID()`
- `index_offset`: `int` = `0`
- `index_count`: `int` = `0`

## `RDAccelerationStructureInstance` : `RefCounted` `[instantiable]`

**Properties:**
- `transform`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `id`: `int` = `0`
- `mask`: `int` = `255`
- `hit_sbt_range`: `int` = `0`
- `flags`: `int` = `0`
- `blas`: `RID` = `RID()`

## `RDAttachmentFormat` : `RefCounted` `[instantiable]`

**Properties:**
- `format`: `int` = `36`
- `samples`: `int` = `0`
- `usage_flags`: `int` = `0`

## `RDFramebufferPass` : `RefCounted` `[instantiable]`

**Properties:**
- `color_attachments`: `PackedInt32Array` = `PackedInt32Array()`
- `input_attachments`: `PackedInt32Array` = `PackedInt32Array()`
- `resolve_attachments`: `PackedInt32Array` = `PackedInt32Array()`
- `preserve_attachments`: `PackedInt32Array` = `PackedInt32Array()`
- `depth_attachment`: `int` = `-1`

## `RDHitGroup` : `RefCounted` `[instantiable]`

**Properties:**
- `closest_hit_shader`: `Object`
- `any_hit_shader`: `Object`
- `intersection_shader`: `Object`

## `RDPipelineColorBlendState` : `RefCounted` `[instantiable]`

**Properties:**
- `enable_logic_op`: `bool` = `false`
- `logic_op`: `int` = `0`
- `blend_constant`: `Color` = `Color(0, 0, 0, 1)`
- `attachments`: `Array` = `[]`

## `RDPipelineColorBlendStateAttachment` : `RefCounted` `[instantiable]`

**Properties:**
- `enable_blend`: `bool` = `false`
- `src_color_blend_factor`: `int` = `0`
- `dst_color_blend_factor`: `int` = `0`
- `color_blend_op`: `int` = `0`
- `src_alpha_blend_factor`: `int` = `0`
- `dst_alpha_blend_factor`: `int` = `0`
- `alpha_blend_op`: `int` = `0`
- `write_r`: `bool` = `true`
- `write_g`: `bool` = `true`
- `write_b`: `bool` = `true`
- `write_a`: `bool` = `true`

## `RDPipelineDepthStencilState` : `RefCounted` `[instantiable]`

**Properties:**
- `enable_depth_test`: `bool` = `false`
- `enable_depth_write`: `bool` = `false`
- `depth_compare_operator`: `int` = `7`
- `enable_depth_range`: `bool` = `false`
- `depth_range_min`: `float` = `0.0`
- `depth_range_max`: `float` = `0.0`
- `enable_stencil`: `bool` = `false`
- `front_op_fail`: `int` = `1`
- `front_op_pass`: `int` = `1`
- `front_op_depth_fail`: `int` = `1`
- `front_op_compare`: `int` = `7`
- `front_op_compare_mask`: `int` = `0`
- `front_op_write_mask`: `int` = `0`
- `front_op_reference`: `int` = `0`
- `back_op_fail`: `int` = `1`
- `back_op_pass`: `int` = `1`
- `back_op_depth_fail`: `int` = `1`
- `back_op_compare`: `int` = `7`
- `back_op_compare_mask`: `int` = `0`
- `back_op_write_mask`: `int` = `0`
- `back_op_reference`: `int` = `0`

## `RDPipelineMultisampleState` : `RefCounted` `[instantiable]`

**Properties:**
- `sample_count`: `int` = `0`
- `enable_sample_shading`: `bool` = `false`
- `min_sample_shading`: `float` = `0.0`
- `enable_alpha_to_coverage`: `bool` = `false`
- `enable_alpha_to_one`: `bool` = `false`
- `sample_masks`: `Array` = `[]`

## `RDPipelineRasterizationState` : `RefCounted` `[instantiable]`

**Properties:**
- `enable_depth_clamp`: `bool` = `false`
- `discard_primitives`: `bool` = `false`
- `wireframe`: `bool` = `false`
- `cull_mode`: `int` = `0`
- `front_face`: `int` = `0`
- `depth_bias_enabled`: `bool` = `false`
- `depth_bias_constant_factor`: `float` = `0.0`
- `depth_bias_clamp`: `float` = `0.0`
- `depth_bias_slope_factor`: `float` = `0.0`
- `line_width`: `float` = `1.0`
- `patch_control_points`: `int` = `1`

## `RDPipelineShader` : `RefCounted` `[instantiable]`

**Properties:**
- `shader`: `RID` = `RID()`
- `specialization_constants`: `Array` = `[]`

## `RDPipelineSpecializationConstant` : `RefCounted` `[instantiable]`

**Properties:**
- `constant_id`: `int` = `0`

## `RDSamplerState` : `RefCounted` `[instantiable]`

**Properties:**
- `mag_filter`: `int` = `0`
- `min_filter`: `int` = `0`
- `mip_filter`: `int` = `0`
- `repeat_u`: `int` = `2`
- `repeat_v`: `int` = `2`
- `repeat_w`: `int` = `2`
- `lod_bias`: `float` = `0.0`
- `use_anisotropy`: `bool` = `false`
- `anisotropy_max`: `float` = `1.0`
- `enable_compare`: `bool` = `false`
- `compare_op`: `int` = `7`
- `min_lod`: `float` = `0.0`
- `max_lod`: `float` = `1e+20`
- `border_color`: `int` = `2`
- `unnormalized_uvw`: `bool` = `false`

## `RDShaderFile` : `Resource` `[instantiable]`

**Properties:**
- `base_error`: `String` = `""`

## `RDShaderSPIRV` : `Resource` `[instantiable]`

**Properties:**
- `bytecode_vertex`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_fragment`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_tesselation_control`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_tesselation_evaluation`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_compute`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_raygen`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_any_hit`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_closest_hit`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_miss`: `PackedByteArray` = `PackedByteArray()`
- `bytecode_intersection`: `PackedByteArray` = `PackedByteArray()`
- `compile_error_vertex`: `String` = `""`
- `compile_error_fragment`: `String` = `""`
- `compile_error_tesselation_control`: `String` = `""`
- `compile_error_tesselation_evaluation`: `String` = `""`
- `compile_error_compute`: `String` = `""`
- `compile_error_raygen`: `String` = `""`
- `compile_error_any_hit`: `String` = `""`
- `compile_error_closest_hit`: `String` = `""`
- `compile_error_miss`: `String` = `""`
- `compile_error_intersection`: `String` = `""`

## `RDShaderSource` : `RefCounted` `[instantiable]`

**Properties:**
- `source_vertex`: `String` = `""`
- `source_fragment`: `String` = `""`
- `source_tesselation_control`: `String` = `""`
- `source_tesselation_evaluation`: `String` = `""`
- `source_compute`: `String` = `""`
- `source_raygen`: `String` = `""`
- `source_any_hit`: `String` = `""`
- `source_closest_hit`: `String` = `""`
- `source_miss`: `String` = `""`
- `source_intersection`: `String` = `""`
- `language`: `int` = `0`

## `RDTextureFormat` : `RefCounted` `[instantiable]`

**Properties:**
- `format`: `int` = `8`
- `width`: `int` = `1`
- `height`: `int` = `1`
- `depth`: `int` = `1`
- `array_layers`: `int` = `1`
- `mipmaps`: `int` = `1`
- `texture_type`: `int` = `1`
- `samples`: `int` = `0`
- `usage_bits`: `int` = `0`
- `is_resolve_buffer`: `bool` = `false`
- `is_discardable`: `bool` = `false`

## `RDTextureView` : `RefCounted` `[instantiable]`

**Properties:**
- `format_override`: `int` = `232`
- `swizzle_r`: `int` = `3`
- `swizzle_g`: `int` = `4`
- `swizzle_b`: `int` = `5`
- `swizzle_a`: `int` = `6`

## `RDUniform` : `RefCounted` `[instantiable]`

**Properties:**
- `uniform_type`: `int` = `3`
- `binding`: `int` = `0`

## `RDVertexAttribute` : `RefCounted` `[instantiable]`

**Properties:**
- `binding`: `int` = `4294967295`
- `location`: `int` = `0`
- `offset`: `int` = `0`
- `format`: `int` = `232`
- `stride`: `int` = `0`
- `frequency`: `int` = `0`

## `RenderingDevice` : `Object` `[abstract/singleton]`

**Enums:**
- `DeviceType`: DEVICE_TYPE_OTHER=0, DEVICE_TYPE_INTEGRATED_GPU=1, DEVICE_TYPE_DISCRETE_GPU=2, DEVICE_TYPE_VIRTUAL_GPU=3, DEVICE_TYPE_CPU=4, DEVICE_TYPE_MAX=5
- `DriverResource`: DRIVER_RESOURCE_LOGICAL_DEVICE=0, DRIVER_RESOURCE_PHYSICAL_DEVICE=1, DRIVER_RESOURCE_TOPMOST_OBJECT=2, DRIVER_RESOURCE_COMMAND_QUEUE=3, DRIVER_RESOURCE_QUEUE_FAMILY=4, DRIVER_RESOURCE_TEXTURE=5, DRIVER_RESOURCE_TEXTURE_VIEW=6, DRIVER_RESOURCE_TEXTURE_DATA_FORMAT=7, DRIVER_RESOURCE_SAMPLER=8, DRIVER_RESOURCE_UNIFORM_SET=9, DRIVER_RESOURCE_BUFFER=10, DRIVER_RESOURCE_COMPUTE_PIPELINE=11, DRIVER_RESOURCE_RENDER_PIPELINE=12, DRIVER_RESOURCE_VULKAN_DEVICE=0, DRIVER_RESOURCE_VULKAN_PHYSICAL_DEVICE=1, DRIVER_RESOURCE_VULKAN_INSTANCE=2, DRIVER_RESOURCE_VULKAN_QUEUE=3, DRIVER_RESOURCE_VULKAN_QUEUE_FAMILY_INDEX=4, DRIVER_RESOURCE_VULKAN_IMAGE=5, DRIVER_RESOURCE_VULKAN_IMAGE_VIEW=6, DRIVER_RESOURCE_VULKAN_IMAGE_NATIVE_TEXTURE_FORMAT=7, DRIVER_RESOURCE_VULKAN_SAMPLER=8, DRIVER_RESOURCE_VULKAN_DESCRIPTOR_SET=9, DRIVER_RESOURCE_VULKAN_BUFFER=10, DRIVER_RESOURCE_VULKAN_COMPUTE_PIPELINE=11, DRIVER_RESOURCE_VULKAN_RENDER_PIPELINE=12
- `DataFormat`: DATA_FORMAT_R4G4_UNORM_PACK8=0, DATA_FORMAT_R4G4B4A4_UNORM_PACK16=1, DATA_FORMAT_B4G4R4A4_UNORM_PACK16=2, DATA_FORMAT_R5G6B5_UNORM_PACK16=3, DATA_FORMAT_B5G6R5_UNORM_PACK16=4, DATA_FORMAT_R5G5B5A1_UNORM_PACK16=5, DATA_FORMAT_B5G5R5A1_UNORM_PACK16=6, DATA_FORMAT_A1R5G5B5_UNORM_PACK16=7, DATA_FORMAT_R8_UNORM=8, DATA_FORMAT_R8_SNORM=9, DATA_FORMAT_R8_USCALED=10, DATA_FORMAT_R8_SSCALED=11, DATA_FORMAT_R8_UINT=12, DATA_FORMAT_R8_SINT=13, DATA_FORMAT_R8_SRGB=14, DATA_FORMAT_R8G8_UNORM=15, DATA_FORMAT_R8G8_SNORM=16, DATA_FORMAT_R8G8_USCALED=17, DATA_FORMAT_R8G8_SSCALED=18, DATA_FORMAT_R8G8_UINT=19, DATA_FORMAT_R8G8_SINT=20, DATA_FORMAT_R8G8_SRGB=21, DATA_FORMAT_R8G8B8_UNORM=22, DATA_FORMAT_R8G8B8_SNORM=23, DATA_FORMAT_R8G8B8_USCALED=24, DATA_FORMAT_R8G8B8_SSCALED=25, DATA_FORMAT_R8G8B8_UINT=26, DATA_FORMAT_R8G8B8_SINT=27, DATA_FORMAT_R8G8B8_SRGB=28, DATA_FORMAT_B8G8R8_UNORM=29, DATA_FORMAT_B8G8R8_SNORM=30, DATA_FORMAT_B8G8R8_USCALED=31, DATA_FORMAT_B8G8R8_SSCALED=32, DATA_FORMAT_B8G8R8_UINT=33, DATA_FORMAT_B8G8R8_SINT=34, DATA_FORMAT_B8G8R8_SRGB=35, DATA_FORMAT_R8G8B8A8_UNORM=36, DATA_FORMAT_R8G8B8A8_SNORM=37, DATA_FORMAT_R8G8B8A8_USCALED=38, DATA_FORMAT_R8G8B8A8_SSCALED=39, DATA_FORMAT_R8G8B8A8_UINT=40, DATA_FORMAT_R8G8B8A8_SINT=41, DATA_FORMAT_R8G8B8A8_SRGB=42, DATA_FORMAT_B8G8R8A8_UNORM=43, DATA_FORMAT_B8G8R8A8_SNORM=44, DATA_FORMAT_B8G8R8A8_USCALED=45, DATA_FORMAT_B8G8R8A8_SSCALED=46, DATA_FORMAT_B8G8R8A8_UINT=47, DATA_FORMAT_B8G8R8A8_SINT=48, DATA_FORMAT_B8G8R8A8_SRGB=49, DATA_FORMAT_A8B8G8R8_UNORM_PACK32=50, DATA_FORMAT_A8B8G8R8_SNORM_PACK32=51, DATA_FORMAT_A8B8G8R8_USCALED_PACK32=52, DATA_FORMAT_A8B8G8R8_SSCALED_PACK32=53, DATA_FORMAT_A8B8G8R8_UINT_PACK32=54, DATA_FORMAT_A8B8G8R8_SINT_PACK32=55, DATA_FORMAT_A8B8G8R8_SRGB_PACK32=56, DATA_FORMAT_A2R10G10B10_UNORM_PACK32=57, DATA_FORMAT_A2R10G10B10_SNORM_PACK32=58, DATA_FORMAT_A2R10G10B10_USCALED_PACK32=59, DATA_FORMAT_A2R10G10B10_SSCALED_PACK32=60, DATA_FORMAT_A2R10G10B10_UINT_PACK32=61, DATA_FORMAT_A2R10G10B10_SINT_PACK32=62, DATA_FORMAT_A2B10G10R10_UNORM_PACK32=63, DATA_FORMAT_A2B10G10R10_SNORM_PACK32=64, DATA_FORMAT_A2B10G10R10_USCALED_PACK32=65, DATA_FORMAT_A2B10G10R10_SSCALED_PACK32=66, DATA_FORMAT_A2B10G10R10_UINT_PACK32=67, DATA_FORMAT_A2B10G10R10_SINT_PACK32=68, DATA_FORMAT_R16_UNORM=69, DATA_FORMAT_R16_SNORM=70, DATA_FORMAT_R16_USCALED=71, DATA_FORMAT_R16_SSCALED=72, DATA_FORMAT_R16_UINT=73, DATA_FORMAT_R16_SINT=74, DATA_FORMAT_R16_SFLOAT=75, DATA_FORMAT_R16G16_UNORM=76, DATA_FORMAT_R16G16_SNORM=77, DATA_FORMAT_R16G16_USCALED=78, DATA_FORMAT_R16G16_SSCALED=79, DATA_FORMAT_R16G16_UINT=80, DATA_FORMAT_R16G16_SINT=81, DATA_FORMAT_R16G16_SFLOAT=82, DATA_FORMAT_R16G16B16_UNORM=83, DATA_FORMAT_R16G16B16_SNORM=84, DATA_FORMAT_R16G16B16_USCALED=85, DATA_FORMAT_R16G16B16_SSCALED=86, DATA_FORMAT_R16G16B16_UINT=87, DATA_FORMAT_R16G16B16_SINT=88, DATA_FORMAT_R16G16B16_SFLOAT=89, DATA_FORMAT_R16G16B16A16_UNORM=90, DATA_FORMAT_R16G16B16A16_SNORM=91, DATA_FORMAT_R16G16B16A16_USCALED=92, DATA_FORMAT_R16G16B16A16_SSCALED=93, DATA_FORMAT_R16G16B16A16_UINT=94, DATA_FORMAT_R16G16B16A16_SINT=95, DATA_FORMAT_R16G16B16A16_SFLOAT=96, DATA_FORMAT_R32_UINT=97, DATA_FORMAT_R32_SINT=98, DATA_FORMAT_R32_SFLOAT=99, DATA_FORMAT_R32G32_UINT=100, DATA_FORMAT_R32G32_SINT=101, DATA_FORMAT_R32G32_SFLOAT=102, DATA_FORMAT_R32G32B32_UINT=103, DATA_FORMAT_R32G32B32_SINT=104, DATA_FORMAT_R32G32B32_SFLOAT=105, DATA_FORMAT_R32G32B32A32_UINT=106, DATA_FORMAT_R32G32B32A32_SINT=107, DATA_FORMAT_R32G32B32A32_SFLOAT=108, DATA_FORMAT_R64_UINT=109, DATA_FORMAT_R64_SINT=110, DATA_FORMAT_R64_SFLOAT=111, DATA_FORMAT_R64G64_UINT=112, DATA_FORMAT_R64G64_SINT=113, DATA_FORMAT_R64G64_SFLOAT=114, DATA_FORMAT_R64G64B64_UINT=115, DATA_FORMAT_R64G64B64_SINT=116, DATA_FORMAT_R64G64B64_SFLOAT=117, DATA_FORMAT_R64G64B64A64_UINT=118, DATA_FORMAT_R64G64B64A64_SINT=119, DATA_FORMAT_R64G64B64A64_SFLOAT=120, DATA_FORMAT_B10G11R11_UFLOAT_PACK32=121, DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32=122, DATA_FORMAT_D16_UNORM=123, DATA_FORMAT_X8_D24_UNORM_PACK32=124, DATA_FORMAT_D32_SFLOAT=125, DATA_FORMAT_S8_UINT=126, DATA_FORMAT_D16_UNORM_S8_UINT=127, DATA_FORMAT_D24_UNORM_S8_UINT=128, DATA_FORMAT_D32_SFLOAT_S8_UINT=129, DATA_FORMAT_BC1_RGB_UNORM_BLOCK=130, DATA_FORMAT_BC1_RGB_SRGB_BLOCK=131, DATA_FORMAT_BC1_RGBA_UNORM_BLOCK=132, DATA_FORMAT_BC1_RGBA_SRGB_BLOCK=133, DATA_FORMAT_BC2_UNORM_BLOCK=134, DATA_FORMAT_BC2_SRGB_BLOCK=135, DATA_FORMAT_BC3_UNORM_BLOCK=136, DATA_FORMAT_BC3_SRGB_BLOCK=137, DATA_FORMAT_BC4_UNORM_BLOCK=138, DATA_FORMAT_BC4_SNORM_BLOCK=139, DATA_FORMAT_BC5_UNORM_BLOCK=140, DATA_FORMAT_BC5_SNORM_BLOCK=141, DATA_FORMAT_BC6H_UFLOAT_BLOCK=142, DATA_FORMAT_BC6H_SFLOAT_BLOCK=143, DATA_FORMAT_BC7_UNORM_BLOCK=144, DATA_FORMAT_BC7_SRGB_BLOCK=145, DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK=146, DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK=147, DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK=148, DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK=149, DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK=150, DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK=151, DATA_FORMAT_EAC_R11_UNORM_BLOCK=152, DATA_FORMAT_EAC_R11_SNORM_BLOCK=153, DATA_FORMAT_EAC_R11G11_UNORM_BLOCK=154, DATA_FORMAT_EAC_R11G11_SNORM_BLOCK=155, DATA_FORMAT_ASTC_4x4_UNORM_BLOCK=156, DATA_FORMAT_ASTC_4x4_SRGB_BLOCK=157, DATA_FORMAT_ASTC_5x4_UNORM_BLOCK=158, DATA_FORMAT_ASTC_5x4_SRGB_BLOCK=159, DATA_FORMAT_ASTC_5x5_UNORM_BLOCK=160, DATA_FORMAT_ASTC_5x5_SRGB_BLOCK=161, DATA_FORMAT_ASTC_6x5_UNORM_BLOCK=162, DATA_FORMAT_ASTC_6x5_SRGB_BLOCK=163, DATA_FORMAT_ASTC_6x6_UNORM_BLOCK=164, DATA_FORMAT_ASTC_6x6_SRGB_BLOCK=165, DATA_FORMAT_ASTC_8x5_UNORM_BLOCK=166, DATA_FORMAT_ASTC_8x5_SRGB_BLOCK=167, DATA_FORMAT_ASTC_8x6_UNORM_BLOCK=168, DATA_FORMAT_ASTC_8x6_SRGB_BLOCK=169, DATA_FORMAT_ASTC_8x8_UNORM_BLOCK=170, DATA_FORMAT_ASTC_8x8_SRGB_BLOCK=171, DATA_FORMAT_ASTC_10x5_UNORM_BLOCK=172, DATA_FORMAT_ASTC_10x5_SRGB_BLOCK=173, DATA_FORMAT_ASTC_10x6_UNORM_BLOCK=174, DATA_FORMAT_ASTC_10x6_SRGB_BLOCK=175, DATA_FORMAT_ASTC_10x8_UNORM_BLOCK=176, DATA_FORMAT_ASTC_10x8_SRGB_BLOCK=177, DATA_FORMAT_ASTC_10x10_UNORM_BLOCK=178, DATA_FORMAT_ASTC_10x10_SRGB_BLOCK=179, DATA_FORMAT_ASTC_12x10_UNORM_BLOCK=180, DATA_FORMAT_ASTC_12x10_SRGB_BLOCK=181, DATA_FORMAT_ASTC_12x12_UNORM_BLOCK=182, DATA_FORMAT_ASTC_12x12_SRGB_BLOCK=183, DATA_FORMAT_G8B8G8R8_422_UNORM=184, DATA_FORMAT_B8G8R8G8_422_UNORM=185, DATA_FORMAT_G8_B8_R8_3PLANE_420_UNORM=186, DATA_FORMAT_G8_B8R8_2PLANE_420_UNORM=187, DATA_FORMAT_G8_B8_R8_3PLANE_422_UNORM=188, DATA_FORMAT_G8_B8R8_2PLANE_422_UNORM=189, DATA_FORMAT_G8_B8_R8_3PLANE_444_UNORM=190, DATA_FORMAT_R10X6_UNORM_PACK16=191, DATA_FORMAT_R10X6G10X6_UNORM_2PACK16=192, DATA_FORMAT_R10X6G10X6B10X6A10X6_UNORM_4PACK16=193, DATA_FORMAT_G10X6B10X6G10X6R10X6_422_UNORM_4PACK16=194, DATA_FORMAT_B10X6G10X6R10X6G10X6_422_UNORM_4PACK16=195, DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16=196, DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16=197, DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_422_UNORM_3PACK16=198, DATA_FORMAT_G10X6_B10X6R10X6_2PLANE_422_UNORM_3PACK16=199, DATA_FORMAT_G10X6_B10X6_R10X6_3PLANE_444_UNORM_3PACK16=200, DATA_FORMAT_R12X4_UNORM_PACK16=201, DATA_FORMAT_R12X4G12X4_UNORM_2PACK16=202, DATA_FORMAT_R12X4G12X4B12X4A12X4_UNORM_4PACK16=203, DATA_FORMAT_G12X4B12X4G12X4R12X4_422_UNORM_4PACK16=204, DATA_FORMAT_B12X4G12X4R12X4G12X4_422_UNORM_4PACK16=205, DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16=206, DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16=207, DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_422_UNORM_3PACK16=208, DATA_FORMAT_G12X4_B12X4R12X4_2PLANE_422_UNORM_3PACK16=209, DATA_FORMAT_G12X4_B12X4_R12X4_3PLANE_444_UNORM_3PACK16=210, DATA_FORMAT_G16B16G16R16_422_UNORM=211, DATA_FORMAT_B16G16R16G16_422_UNORM=212, DATA_FORMAT_G16_B16_R16_3PLANE_420_UNORM=213, DATA_FORMAT_G16_B16R16_2PLANE_420_UNORM=214, DATA_FORMAT_G16_B16_R16_3PLANE_422_UNORM=215, DATA_FORMAT_G16_B16R16_2PLANE_422_UNORM=216, DATA_FORMAT_G16_B16_R16_3PLANE_444_UNORM=217, DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK=218, DATA_FORMAT_ASTC_5x4_SFLOAT_BLOCK=219, DATA_FORMAT_ASTC_5x5_SFLOAT_BLOCK=220, DATA_FORMAT_ASTC_6x5_SFLOAT_BLOCK=221, DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK=222, DATA_FORMAT_ASTC_8x5_SFLOAT_BLOCK=223, DATA_FORMAT_ASTC_8x6_SFLOAT_BLOCK=224, DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK=225, DATA_FORMAT_ASTC_10x5_SFLOAT_BLOCK=226, DATA_FORMAT_ASTC_10x6_SFLOAT_BLOCK=227, DATA_FORMAT_ASTC_10x8_SFLOAT_BLOCK=228, DATA_FORMAT_ASTC_10x10_SFLOAT_BLOCK=229, DATA_FORMAT_ASTC_12x10_SFLOAT_BLOCK=230, DATA_FORMAT_ASTC_12x12_SFLOAT_BLOCK=231, DATA_FORMAT_MAX=232
- `BarrierMask`: BARRIER_MASK_VERTEX=1, BARRIER_MASK_FRAGMENT=8, BARRIER_MASK_COMPUTE=2, BARRIER_MASK_TRANSFER=4, BARRIER_MASK_RASTER=9, BARRIER_MASK_ALL_BARRIERS=32767, BARRIER_MASK_NO_BARRIER=32768
- `TextureType`: TEXTURE_TYPE_1D=0, TEXTURE_TYPE_2D=1, TEXTURE_TYPE_3D=2, TEXTURE_TYPE_CUBE=3, TEXTURE_TYPE_1D_ARRAY=4, TEXTURE_TYPE_2D_ARRAY=5, TEXTURE_TYPE_CUBE_ARRAY=6, TEXTURE_TYPE_MAX=7
- `TextureSamples`: TEXTURE_SAMPLES_1=0, TEXTURE_SAMPLES_2=1, TEXTURE_SAMPLES_4=2, TEXTURE_SAMPLES_8=3, TEXTURE_SAMPLES_16=4, TEXTURE_SAMPLES_32=5, TEXTURE_SAMPLES_64=6, TEXTURE_SAMPLES_MAX=7
- `TextureUsageBits`: TEXTURE_USAGE_SAMPLING_BIT=1, TEXTURE_USAGE_COLOR_ATTACHMENT_BIT=2, TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT=4, TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT=4096, TEXTURE_USAGE_STORAGE_BIT=8, TEXTURE_USAGE_STORAGE_ATOMIC_BIT=16, TEXTURE_USAGE_CPU_READ_BIT=32, TEXTURE_USAGE_CAN_UPDATE_BIT=64, TEXTURE_USAGE_CAN_COPY_FROM_BIT=128, TEXTURE_USAGE_CAN_COPY_TO_BIT=256, TEXTURE_USAGE_INPUT_ATTACHMENT_BIT=512
- `TextureSwizzle`: TEXTURE_SWIZZLE_IDENTITY=0, TEXTURE_SWIZZLE_ZERO=1, TEXTURE_SWIZZLE_ONE=2, TEXTURE_SWIZZLE_R=3, TEXTURE_SWIZZLE_G=4, TEXTURE_SWIZZLE_B=5, TEXTURE_SWIZZLE_A=6, TEXTURE_SWIZZLE_MAX=7
- `TextureSliceType`: TEXTURE_SLICE_2D=0, TEXTURE_SLICE_CUBEMAP=1, TEXTURE_SLICE_3D=2, TEXTURE_SLICE_2D_ARRAY=3
- `SamplerFilter`: SAMPLER_FILTER_NEAREST=0, SAMPLER_FILTER_LINEAR=1
- `SamplerRepeatMode`: SAMPLER_REPEAT_MODE_REPEAT=0, SAMPLER_REPEAT_MODE_MIRRORED_REPEAT=1, SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE=2, SAMPLER_REPEAT_MODE_CLAMP_TO_BORDER=3, SAMPLER_REPEAT_MODE_MIRROR_CLAMP_TO_EDGE=4, SAMPLER_REPEAT_MODE_MAX=5
- `SamplerBorderColor`: SAMPLER_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK=0, SAMPLER_BORDER_COLOR_INT_TRANSPARENT_BLACK=1, SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_BLACK=2, SAMPLER_BORDER_COLOR_INT_OPAQUE_BLACK=3, SAMPLER_BORDER_COLOR_FLOAT_OPAQUE_WHITE=4, SAMPLER_BORDER_COLOR_INT_OPAQUE_WHITE=5, SAMPLER_BORDER_COLOR_MAX=6
- `VertexFrequency`: VERTEX_FREQUENCY_VERTEX=0, VERTEX_FREQUENCY_INSTANCE=1
- `IndexBufferFormat`: INDEX_BUFFER_FORMAT_UINT16=0, INDEX_BUFFER_FORMAT_UINT32=1
- `StorageBufferUsage`: STORAGE_BUFFER_USAGE_DISPATCH_INDIRECT=1
- `BufferCreationBits`: BUFFER_CREATION_DEVICE_ADDRESS_BIT=1, BUFFER_CREATION_AS_STORAGE_BIT=2, BUFFER_CREATION_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT=8
- `AccelerationStructureFlagBits`: ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT=1, ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT=2, ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT=4, ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT=8, ACCELERATION_STRUCTURE_LOW_MEMORY_BIT=16
- `AccelerationStructureGeometryFlagBits`: ACCELERATION_STRUCTURE_GEOMETRY_OPAQUE_BIT=1, ACCELERATION_STRUCTURE_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT=2
- `AccelerationStructureInstanceFlagBits`: ACCELERATION_STRUCTURE_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT=1, ACCELERATION_STRUCTURE_INSTANCE_TRIANGLE_FLIP_FACING_BIT=2, ACCELERATION_STRUCTURE_INSTANCE_FORCE_OPAQUE_BIT=4, ACCELERATION_STRUCTURE_INSTANCE_FORCE_NO_OPAQUE_BIT=8
- `UniformType`: UNIFORM_TYPE_SAMPLER=0, UNIFORM_TYPE_SAMPLER_WITH_TEXTURE=1, UNIFORM_TYPE_TEXTURE=2, UNIFORM_TYPE_IMAGE=3, UNIFORM_TYPE_TEXTURE_BUFFER=4, UNIFORM_TYPE_SAMPLER_WITH_TEXTURE_BUFFER=5, UNIFORM_TYPE_IMAGE_BUFFER=6, UNIFORM_TYPE_UNIFORM_BUFFER=7, UNIFORM_TYPE_STORAGE_BUFFER=8, UNIFORM_TYPE_INPUT_ATTACHMENT=9, UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC=10, UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC=11, UNIFORM_TYPE_ACCELERATION_STRUCTURE=12, UNIFORM_TYPE_MAX=13
- `RenderPrimitive`: RENDER_PRIMITIVE_POINTS=0, RENDER_PRIMITIVE_LINES=1, RENDER_PRIMITIVE_LINES_WITH_ADJACENCY=2, RENDER_PRIMITIVE_LINESTRIPS=3, RENDER_PRIMITIVE_LINESTRIPS_WITH_ADJACENCY=4, RENDER_PRIMITIVE_TRIANGLES=5, RENDER_PRIMITIVE_TRIANGLES_WITH_ADJACENCY=6, RENDER_PRIMITIVE_TRIANGLE_STRIPS=7, RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_AJACENCY=8, RENDER_PRIMITIVE_TRIANGLE_STRIPS_WITH_RESTART_INDEX=9, RENDER_PRIMITIVE_TESSELATION_PATCH=10, RENDER_PRIMITIVE_MAX=11
- `PolygonCullMode`: POLYGON_CULL_DISABLED=0, POLYGON_CULL_FRONT=1, POLYGON_CULL_BACK=2
- `PolygonFrontFace`: POLYGON_FRONT_FACE_CLOCKWISE=0, POLYGON_FRONT_FACE_COUNTER_CLOCKWISE=1
- `StencilOperation`: STENCIL_OP_KEEP=0, STENCIL_OP_ZERO=1, STENCIL_OP_REPLACE=2, STENCIL_OP_INCREMENT_AND_CLAMP=3, STENCIL_OP_DECREMENT_AND_CLAMP=4, STENCIL_OP_INVERT=5, STENCIL_OP_INCREMENT_AND_WRAP=6, STENCIL_OP_DECREMENT_AND_WRAP=7, STENCIL_OP_MAX=8
- `CompareOperator`: COMPARE_OP_NEVER=0, COMPARE_OP_LESS=1, COMPARE_OP_EQUAL=2, COMPARE_OP_LESS_OR_EQUAL=3, COMPARE_OP_GREATER=4, COMPARE_OP_NOT_EQUAL=5, COMPARE_OP_GREATER_OR_EQUAL=6, COMPARE_OP_ALWAYS=7, COMPARE_OP_MAX=8
- `LogicOperation`: LOGIC_OP_CLEAR=0, LOGIC_OP_AND=1, LOGIC_OP_AND_REVERSE=2, LOGIC_OP_COPY=3, LOGIC_OP_AND_INVERTED=4, LOGIC_OP_NO_OP=5, LOGIC_OP_XOR=6, LOGIC_OP_OR=7, LOGIC_OP_NOR=8, LOGIC_OP_EQUIVALENT=9, LOGIC_OP_INVERT=10, LOGIC_OP_OR_REVERSE=11, LOGIC_OP_COPY_INVERTED=12, LOGIC_OP_OR_INVERTED=13, LOGIC_OP_NAND=14, LOGIC_OP_SET=15, LOGIC_OP_MAX=16
- `BlendFactor`: BLEND_FACTOR_ZERO=0, BLEND_FACTOR_ONE=1, BLEND_FACTOR_SRC_COLOR=2, BLEND_FACTOR_ONE_MINUS_SRC_COLOR=3, BLEND_FACTOR_DST_COLOR=4, BLEND_FACTOR_ONE_MINUS_DST_COLOR=5, BLEND_FACTOR_SRC_ALPHA=6, BLEND_FACTOR_ONE_MINUS_SRC_ALPHA=7, BLEND_FACTOR_DST_ALPHA=8, BLEND_FACTOR_ONE_MINUS_DST_ALPHA=9, BLEND_FACTOR_CONSTANT_COLOR=10, BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR=11, BLEND_FACTOR_CONSTANT_ALPHA=12, BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA=13, BLEND_FACTOR_SRC_ALPHA_SATURATE=14, BLEND_FACTOR_SRC1_COLOR=15, BLEND_FACTOR_ONE_MINUS_SRC1_COLOR=16, BLEND_FACTOR_SRC1_ALPHA=17, BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA=18, BLEND_FACTOR_MAX=19
- `BlendOperation`: BLEND_OP_ADD=0, BLEND_OP_SUBTRACT=1, BLEND_OP_REVERSE_SUBTRACT=2, BLEND_OP_MINIMUM=3, BLEND_OP_MAXIMUM=4, BLEND_OP_MAX=5
- `PipelineDynamicStateFlags`: DYNAMIC_STATE_LINE_WIDTH=1, DYNAMIC_STATE_DEPTH_BIAS=2, DYNAMIC_STATE_BLEND_CONSTANTS=4, DYNAMIC_STATE_DEPTH_BOUNDS=8, DYNAMIC_STATE_STENCIL_COMPARE_MASK=16, DYNAMIC_STATE_STENCIL_WRITE_MASK=32, DYNAMIC_STATE_STENCIL_REFERENCE=64
- `InitialAction`: INITIAL_ACTION_LOAD=0, INITIAL_ACTION_CLEAR=1, INITIAL_ACTION_DISCARD=2, INITIAL_ACTION_MAX=3, INITIAL_ACTION_CLEAR_REGION=1, INITIAL_ACTION_CLEAR_REGION_CONTINUE=1, INITIAL_ACTION_KEEP=0, INITIAL_ACTION_DROP=2, INITIAL_ACTION_CONTINUE=0
- `FinalAction`: FINAL_ACTION_STORE=0, FINAL_ACTION_DISCARD=1, FINAL_ACTION_MAX=2, FINAL_ACTION_READ=0, FINAL_ACTION_CONTINUE=0
- `ShaderStage`: SHADER_STAGE_VERTEX=0, SHADER_STAGE_FRAGMENT=1, SHADER_STAGE_TESSELATION_CONTROL=2, SHADER_STAGE_TESSELATION_EVALUATION=3, SHADER_STAGE_COMPUTE=4, SHADER_STAGE_RAYGEN=5, SHADER_STAGE_ANY_HIT=6, SHADER_STAGE_CLOSEST_HIT=7, SHADER_STAGE_MISS=8, SHADER_STAGE_INTERSECTION=9, SHADER_STAGE_MAX=10, SHADER_STAGE_VERTEX_BIT=1, SHADER_STAGE_FRAGMENT_BIT=2, SHADER_STAGE_TESSELATION_CONTROL_BIT=4, SHADER_STAGE_TESSELATION_EVALUATION_BIT=8, SHADER_STAGE_COMPUTE_BIT=16, SHADER_STAGE_RAYGEN_BIT=32, SHADER_STAGE_ANY_HIT_BIT=64, SHADER_STAGE_CLOSEST_HIT_BIT=128, SHADER_STAGE_MISS_BIT=256, SHADER_STAGE_INTERSECTION_BIT=512
- `ShaderLanguage`: SHADER_LANGUAGE_GLSL=0, SHADER_LANGUAGE_HLSL=1
- `PipelineSpecializationConstantType`: PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL=0, PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT=1, PIPELINE_SPECIALIZATION_CONSTANT_TYPE_FLOAT=2
- `Features`: SUPPORTS_METALFX_SPATIAL=3, SUPPORTS_METALFX_TEMPORAL=4, SUPPORTS_BUFFER_DEVICE_ADDRESS=6, SUPPORTS_IMAGE_ATOMIC_32_BIT=7, SUPPORTS_RAY_QUERY=11, SUPPORTS_RAYTRACING_PIPELINE=12, SUPPORTS_HDR_OUTPUT=13, SUPPORTS_RASTERIZATION_RATE_MAP=14
- `Limit`: LIMIT_MAX_BOUND_UNIFORM_SETS=0, LIMIT_MAX_FRAMEBUFFER_COLOR_ATTACHMENTS=1, LIMIT_MAX_TEXTURES_PER_UNIFORM_SET=2, LIMIT_MAX_SAMPLERS_PER_UNIFORM_SET=3, LIMIT_MAX_STORAGE_BUFFERS_PER_UNIFORM_SET=4, LIMIT_MAX_STORAGE_IMAGES_PER_UNIFORM_SET=5, LIMIT_MAX_UNIFORM_BUFFERS_PER_UNIFORM_SET=6, LIMIT_MAX_DRAW_INDEXED_INDEX=7, LIMIT_MAX_FRAMEBUFFER_HEIGHT=8, LIMIT_MAX_FRAMEBUFFER_WIDTH=9, LIMIT_MAX_TEXTURE_ARRAY_LAYERS=10, LIMIT_MAX_TEXTURE_SIZE_1D=11, LIMIT_MAX_TEXTURE_SIZE_2D=12, LIMIT_MAX_TEXTURE_SIZE_3D=13, LIMIT_MAX_TEXTURE_SIZE_CUBE=14, LIMIT_MAX_TEXTURES_PER_SHADER_STAGE=15, LIMIT_MAX_SAMPLERS_PER_SHADER_STAGE=16, LIMIT_MAX_STORAGE_BUFFERS_PER_SHADER_STAGE=17, LIMIT_MAX_STORAGE_IMAGES_PER_SHADER_STAGE=18, LIMIT_MAX_UNIFORM_BUFFERS_PER_SHADER_STAGE=19, LIMIT_MAX_PUSH_CONSTANT_SIZE=20, LIMIT_MAX_UNIFORM_BUFFER_SIZE=21, LIMIT_MAX_VERTEX_INPUT_ATTRIBUTE_OFFSET=22, LIMIT_MAX_VERTEX_INPUT_ATTRIBUTES=23, LIMIT_MAX_VERTEX_INPUT_BINDINGS=24, LIMIT_MAX_VERTEX_INPUT_BINDING_STRIDE=25, LIMIT_MIN_UNIFORM_BUFFER_OFFSET_ALIGNMENT=26, LIMIT_MAX_COMPUTE_SHARED_MEMORY_SIZE=27, LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_X=28, LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Y=29, LIMIT_MAX_COMPUTE_WORKGROUP_COUNT_Z=30, LIMIT_MAX_COMPUTE_WORKGROUP_INVOCATIONS=31, LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_X=32, LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Y=33, LIMIT_MAX_COMPUTE_WORKGROUP_SIZE_Z=34, LIMIT_MAX_VIEWPORT_DIMENSIONS_X=35, LIMIT_MAX_VIEWPORT_DIMENSIONS_Y=36, LIMIT_METALFX_TEMPORAL_SCALER_MIN_SCALE=46, LIMIT_METALFX_TEMPORAL_SCALER_MAX_SCALE=47
- `MemoryType`: MEMORY_TEXTURES=0, MEMORY_BUFFERS=1, MEMORY_TOTAL=2
- `BreadcrumbMarker`: NONE=0, REFLECTION_PROBES=65536, SKY_PASS=131072, LIGHTMAPPER_PASS=196608, SHADOW_PASS_DIRECTIONAL=262144, SHADOW_PASS_CUBE=327680, OPAQUE_PASS=393216, ALPHA_PASS=458752, TRANSPARENT_PASS=524288, POST_PROCESSING_PASS=589824, BLIT_PASS=655360, UI_PASS=720896, DEBUG_PASS=786432
- `DrawFlags`: DRAW_DEFAULT_ALL=0, DRAW_CLEAR_COLOR_0=1, DRAW_CLEAR_COLOR_1=2, DRAW_CLEAR_COLOR_2=4, DRAW_CLEAR_COLOR_3=8, DRAW_CLEAR_COLOR_4=16, DRAW_CLEAR_COLOR_5=32, DRAW_CLEAR_COLOR_6=64, DRAW_CLEAR_COLOR_7=128, DRAW_CLEAR_COLOR_MASK=255, DRAW_CLEAR_COLOR_ALL=255, DRAW_IGNORE_COLOR_0=256, DRAW_IGNORE_COLOR_1=512, DRAW_IGNORE_COLOR_2=1024, DRAW_IGNORE_COLOR_3=2048, DRAW_IGNORE_COLOR_4=4096, DRAW_IGNORE_COLOR_5=8192, DRAW_IGNORE_COLOR_6=16384, DRAW_IGNORE_COLOR_7=32768, DRAW_IGNORE_COLOR_MASK=65280, DRAW_IGNORE_COLOR_ALL=65280, DRAW_CLEAR_DEPTH=65536, DRAW_IGNORE_DEPTH=131072, DRAW_CLEAR_STENCIL=262144, DRAW_IGNORE_STENCIL=524288, DRAW_CLEAR_ALL=327935, DRAW_IGNORE_ALL=720640

## `RenderingServer` : `Object` `[abstract/singleton]`

**Properties:**
- `render_loop_enabled`: `bool`

**Enums:**
- `TextureType`: TEXTURE_TYPE_2D=0, TEXTURE_TYPE_LAYERED=1, TEXTURE_TYPE_3D=2
- `TextureLayeredType`: TEXTURE_LAYERED_2D_ARRAY=0, TEXTURE_LAYERED_CUBEMAP=1, TEXTURE_LAYERED_CUBEMAP_ARRAY=2
- `CubeMapLayer`: CUBEMAP_LAYER_LEFT=0, CUBEMAP_LAYER_RIGHT=1, CUBEMAP_LAYER_BOTTOM=2, CUBEMAP_LAYER_TOP=3, CUBEMAP_LAYER_FRONT=4, CUBEMAP_LAYER_BACK=5
- `TextureDrawableFormat`: TEXTURE_DRAWABLE_FORMAT_RGBA8=0, TEXTURE_DRAWABLE_FORMAT_RGBA8_SRGB=1, TEXTURE_DRAWABLE_FORMAT_RGBAH=2, TEXTURE_DRAWABLE_FORMAT_RGBAF=3
- `ShaderMode`: SHADER_SPATIAL=0, SHADER_CANVAS_ITEM=1, SHADER_PARTICLES=2, SHADER_SKY=3, SHADER_FOG=4, SHADER_TEXTURE_BLIT=5, SHADER_MAX=6
- `ArrayType`: ARRAY_VERTEX=0, ARRAY_NORMAL=1, ARRAY_TANGENT=2, ARRAY_COLOR=3, ARRAY_TEX_UV=4, ARRAY_TEX_UV2=5, ARRAY_CUSTOM0=6, ARRAY_CUSTOM1=7, ARRAY_CUSTOM2=8, ARRAY_CUSTOM3=9, ARRAY_BONES=10, ARRAY_WEIGHTS=11, ARRAY_INDEX=12, ARRAY_MAX=13
- `ArrayCustomFormat`: ARRAY_CUSTOM_RGBA8_UNORM=0, ARRAY_CUSTOM_RGBA8_SNORM=1, ARRAY_CUSTOM_RG_HALF=2, ARRAY_CUSTOM_RGBA_HALF=3, ARRAY_CUSTOM_R_FLOAT=4, ARRAY_CUSTOM_RG_FLOAT=5, ARRAY_CUSTOM_RGB_FLOAT=6, ARRAY_CUSTOM_RGBA_FLOAT=7, ARRAY_CUSTOM_MAX=8
- `ArrayFormat`: ARRAY_FORMAT_VERTEX=1, ARRAY_FORMAT_NORMAL=2, ARRAY_FORMAT_TANGENT=4, ARRAY_FORMAT_COLOR=8, ARRAY_FORMAT_TEX_UV=16, ARRAY_FORMAT_TEX_UV2=32, ARRAY_FORMAT_CUSTOM0=64, ARRAY_FORMAT_CUSTOM1=128, ARRAY_FORMAT_CUSTOM2=256, ARRAY_FORMAT_CUSTOM3=512, ARRAY_FORMAT_BONES=1024, ARRAY_FORMAT_WEIGHTS=2048, ARRAY_FORMAT_INDEX=4096, ARRAY_FORMAT_BLEND_SHAPE_MASK=7, ARRAY_FORMAT_CUSTOM_BASE=13, ARRAY_FORMAT_CUSTOM_BITS=3, ARRAY_FORMAT_CUSTOM0_SHIFT=13, ARRAY_FORMAT_CUSTOM1_SHIFT=16, ARRAY_FORMAT_CUSTOM2_SHIFT=19, ARRAY_FORMAT_CUSTOM3_SHIFT=22, ARRAY_FORMAT_CUSTOM_MASK=7, ARRAY_COMPRESS_FLAGS_BASE=25, ARRAY_FLAG_USE_2D_VERTICES=33554432, ARRAY_FLAG_USE_DYNAMIC_UPDATE=67108864, ARRAY_FLAG_USE_8_BONE_WEIGHTS=134217728, ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY=268435456, ARRAY_FLAG_COMPRESS_ATTRIBUTES=536870912, ARRAY_FLAG_USE_STORAGE_BUFFER=1073741824, ARRAY_FLAG_FORMAT_VERSION_BASE=35, ARRAY_FLAG_FORMAT_VERSION_SHIFT=35, ARRAY_FLAG_FORMAT_VERSION_1=0, ARRAY_FLAG_FORMAT_VERSION_2=34359738368, ARRAY_FLAG_FORMAT_CURRENT_VERSION=34359738368, ARRAY_FLAG_FORMAT_VERSION_MASK=255
- `PrimitiveType`: PRIMITIVE_POINTS=0, PRIMITIVE_LINES=1, PRIMITIVE_LINE_STRIP=2, PRIMITIVE_TRIANGLES=3, PRIMITIVE_TRIANGLE_STRIP=4, PRIMITIVE_MAX=5
- `BlendShapeMode`: BLEND_SHAPE_MODE_NORMALIZED=0, BLEND_SHAPE_MODE_RELATIVE=1
- `MultimeshTransformFormat`: MULTIMESH_TRANSFORM_2D=0, MULTIMESH_TRANSFORM_3D=1
- `MultimeshPhysicsInterpolationQuality`: MULTIMESH_INTERP_QUALITY_FAST=0, MULTIMESH_INTERP_QUALITY_HIGH=1
- `LightProjectorFilter`: LIGHT_PROJECTOR_FILTER_NEAREST=0, LIGHT_PROJECTOR_FILTER_LINEAR=1, LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS=2, LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS=3, LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC=4, LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC=5
- `LightType`: LIGHT_DIRECTIONAL=0, LIGHT_OMNI=1, LIGHT_SPOT=2, LIGHT_AREA=3
- `LightParam`: LIGHT_PARAM_ENERGY=0, LIGHT_PARAM_INDIRECT_ENERGY=1, LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY=2, LIGHT_PARAM_SPECULAR=3, LIGHT_PARAM_RANGE=4, LIGHT_PARAM_SIZE=5, LIGHT_PARAM_ATTENUATION=6, LIGHT_PARAM_SPOT_ANGLE=7, LIGHT_PARAM_SPOT_ATTENUATION=8, LIGHT_PARAM_SHADOW_MAX_DISTANCE=9, LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET=10, LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET=11, LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET=12, LIGHT_PARAM_SHADOW_FADE_START=13, LIGHT_PARAM_SHADOW_NORMAL_BIAS=14, LIGHT_PARAM_SHADOW_BIAS=15, LIGHT_PARAM_SHADOW_PANCAKE_SIZE=16, LIGHT_PARAM_SHADOW_OPACITY=17, LIGHT_PARAM_SHADOW_BLUR=18, LIGHT_PARAM_TRANSMITTANCE_BIAS=19, LIGHT_PARAM_INTENSITY=20, LIGHT_PARAM_CONTACT_SHADOW_BLUR=21, LIGHT_PARAM_MAX=22
- `LightBakeMode`: LIGHT_BAKE_DISABLED=0, LIGHT_BAKE_STATIC=1, LIGHT_BAKE_DYNAMIC=2
- `LightOmniShadowMode`: LIGHT_OMNI_SHADOW_DUAL_PARABOLOID=0, LIGHT_OMNI_SHADOW_CUBE=1
- `LightDirectionalShadowMode`: LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL=0, LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS=1, LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS=2
- `LightDirectionalSkyMode`: LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY=0, LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY=1, LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY=2
- `ShadowQuality`: SHADOW_QUALITY_HARD=0, SHADOW_QUALITY_SOFT_VERY_LOW=1, SHADOW_QUALITY_SOFT_LOW=2, SHADOW_QUALITY_SOFT_MEDIUM=3, SHADOW_QUALITY_SOFT_HIGH=4, SHADOW_QUALITY_SOFT_ULTRA=5, SHADOW_QUALITY_MAX=6
- `ReflectionProbeUpdateMode`: REFLECTION_PROBE_UPDATE_ONCE=0, REFLECTION_PROBE_UPDATE_ALWAYS=1
- `ReflectionProbeAmbientMode`: REFLECTION_PROBE_AMBIENT_DISABLED=0, REFLECTION_PROBE_AMBIENT_ENVIRONMENT=1, REFLECTION_PROBE_AMBIENT_COLOR=2
- `DecalTexture`: DECAL_TEXTURE_ALBEDO=0, DECAL_TEXTURE_NORMAL=1, DECAL_TEXTURE_ORM=2, DECAL_TEXTURE_EMISSION=3, DECAL_TEXTURE_MAX=4
- `DecalFilter`: DECAL_FILTER_NEAREST=0, DECAL_FILTER_LINEAR=1, DECAL_FILTER_NEAREST_MIPMAPS=2, DECAL_FILTER_LINEAR_MIPMAPS=3, DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC=4, DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC=5
- `VoxelGIQuality`: VOXEL_GI_QUALITY_LOW=0, VOXEL_GI_QUALITY_HIGH=1
- `ParticlesMode`: PARTICLES_MODE_2D=0, PARTICLES_MODE_3D=1
- `ParticlesTransformAlign`: PARTICLES_TRANSFORM_ALIGN_DISABLED=0, PARTICLES_TRANSFORM_ALIGN_Z_BILLBOARD=1, PARTICLES_TRANSFORM_ALIGN_Y_TO_VELOCITY=2, PARTICLES_TRANSFORM_ALIGN_Z_BILLBOARD_Y_TO_VELOCITY=3, PARTICLES_TRANSFORM_ALIGN_LOCAL_BILLBOARD=4
- `ParticlesTransformAlignCustomSrc`: PARTICLES_ALIGN_CHANNEL_FILTER_DISABLED=0, PARTICLES_ALIGN_CHANNEL_FILTER_X=1, PARTICLES_ALIGN_CHANNEL_FILTER_Y=2, PARTICLES_ALIGN_CHANNEL_FILTER_Z=3, PARTICLES_ALIGN_CHANNEL_FILTER_W=4
- `ParticlesTransformAlignAxis`: PARTICLES_ALIGN_AXIS_X=0, PARTICLES_ALIGN_AXIS_Y=1
- `ParticlesDrawOrder`: PARTICLES_DRAW_ORDER_INDEX=0, PARTICLES_DRAW_ORDER_LIFETIME=1, PARTICLES_DRAW_ORDER_REVERSE_LIFETIME=2, PARTICLES_DRAW_ORDER_VIEW_DEPTH=3
- `ParticlesCollisionType`: PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT=0, PARTICLES_COLLISION_TYPE_BOX_ATTRACT=1, PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT=2, PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE=3, PARTICLES_COLLISION_TYPE_BOX_COLLIDE=4, PARTICLES_COLLISION_TYPE_SDF_COLLIDE=5, PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE=6
- `ParticlesCollisionHeightfieldResolution`: PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_256=0, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_512=1, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_1024=2, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_2048=3, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_4096=4, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_8192=5, PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX=6
- `FogVolumeShape`: FOG_VOLUME_SHAPE_ELLIPSOID=0, FOG_VOLUME_SHAPE_CONE=1, FOG_VOLUME_SHAPE_CYLINDER=2, FOG_VOLUME_SHAPE_BOX=3, FOG_VOLUME_SHAPE_WORLD=4, FOG_VOLUME_SHAPE_MAX=5
- `ViewportScaling3DMode`: VIEWPORT_SCALING_3D_MODE_BILINEAR=0, VIEWPORT_SCALING_3D_MODE_FSR=1, VIEWPORT_SCALING_3D_MODE_FSR2=2, VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL=3, VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL=4, VIEWPORT_SCALING_3D_MODE_NEAREST=5, VIEWPORT_SCALING_3D_MODE_MAX=6
- `ViewportUpdateMode`: VIEWPORT_UPDATE_DISABLED=0, VIEWPORT_UPDATE_ONCE=1, VIEWPORT_UPDATE_WHEN_VISIBLE=2, VIEWPORT_UPDATE_WHEN_PARENT_VISIBLE=3, VIEWPORT_UPDATE_ALWAYS=4
- `ViewportClearMode`: VIEWPORT_CLEAR_ALWAYS=0, VIEWPORT_CLEAR_NEVER=1, VIEWPORT_CLEAR_ONLY_NEXT_FRAME=2
- `ViewportEnvironmentMode`: VIEWPORT_ENVIRONMENT_DISABLED=0, VIEWPORT_ENVIRONMENT_ENABLED=1, VIEWPORT_ENVIRONMENT_INHERIT=2, VIEWPORT_ENVIRONMENT_MAX=3
- `ViewportSDFOversize`: VIEWPORT_SDF_OVERSIZE_100_PERCENT=0, VIEWPORT_SDF_OVERSIZE_120_PERCENT=1, VIEWPORT_SDF_OVERSIZE_150_PERCENT=2, VIEWPORT_SDF_OVERSIZE_200_PERCENT=3, VIEWPORT_SDF_OVERSIZE_MAX=4
- `ViewportSDFScale`: VIEWPORT_SDF_SCALE_100_PERCENT=0, VIEWPORT_SDF_SCALE_50_PERCENT=1, VIEWPORT_SDF_SCALE_25_PERCENT=2, VIEWPORT_SDF_SCALE_MAX=3
- `ViewportMSAA`: VIEWPORT_MSAA_DISABLED=0, VIEWPORT_MSAA_2X=1, VIEWPORT_MSAA_4X=2, VIEWPORT_MSAA_8X=3, VIEWPORT_MSAA_MAX=4
- `ViewportAnisotropicFiltering`: VIEWPORT_ANISOTROPY_DISABLED=0, VIEWPORT_ANISOTROPY_2X=1, VIEWPORT_ANISOTROPY_4X=2, VIEWPORT_ANISOTROPY_8X=3, VIEWPORT_ANISOTROPY_16X=4, VIEWPORT_ANISOTROPY_MAX=5
- `ViewportScreenSpaceAA`: VIEWPORT_SCREEN_SPACE_AA_DISABLED=0, VIEWPORT_SCREEN_SPACE_AA_FXAA=1, VIEWPORT_SCREEN_SPACE_AA_SMAA=2, VIEWPORT_SCREEN_SPACE_AA_MAX=3
- `ViewportOcclusionCullingBuildQuality`: VIEWPORT_OCCLUSION_BUILD_QUALITY_LOW=0, VIEWPORT_OCCLUSION_BUILD_QUALITY_MEDIUM=1, VIEWPORT_OCCLUSION_BUILD_QUALITY_HIGH=2
- `ViewportRenderInfo`: VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME=0, VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME=1, VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME=2, VIEWPORT_RENDER_INFO_MAX=3
- `ViewportRenderInfoType`: VIEWPORT_RENDER_INFO_TYPE_VISIBLE=0, VIEWPORT_RENDER_INFO_TYPE_SHADOW=1, VIEWPORT_RENDER_INFO_TYPE_CANVAS=2, VIEWPORT_RENDER_INFO_TYPE_MAX=3
- `ViewportDebugDraw`: VIEWPORT_DEBUG_DRAW_DISABLED=0, VIEWPORT_DEBUG_DRAW_UNSHADED=1, VIEWPORT_DEBUG_DRAW_LIGHTING=2, VIEWPORT_DEBUG_DRAW_OVERDRAW=3, VIEWPORT_DEBUG_DRAW_WIREFRAME=4, VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER=5, VIEWPORT_DEBUG_DRAW_VOXEL_GI_ALBEDO=6, VIEWPORT_DEBUG_DRAW_VOXEL_GI_LIGHTING=7, VIEWPORT_DEBUG_DRAW_VOXEL_GI_EMISSION=8, VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS=9, VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS=10, VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE=11, VIEWPORT_DEBUG_DRAW_SSAO=12, VIEWPORT_DEBUG_DRAW_SSIL=13, VIEWPORT_DEBUG_DRAW_PSSM_SPLITS=14, VIEWPORT_DEBUG_DRAW_DECAL_ATLAS=15, VIEWPORT_DEBUG_DRAW_SDFGI=16, VIEWPORT_DEBUG_DRAW_SDFGI_PROBES=17, VIEWPORT_DEBUG_DRAW_GI_BUFFER=18, VIEWPORT_DEBUG_DRAW_DISABLE_LOD=19, VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS=20, VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS=21, VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS=22, VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES=23, VIEWPORT_DEBUG_DRAW_OCCLUDERS=24, VIEWPORT_DEBUG_DRAW_MOTION_VECTORS=25, VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER=26
- `ViewportVRSMode`: VIEWPORT_VRS_DISABLED=0, VIEWPORT_VRS_TEXTURE=1, VIEWPORT_VRS_XR=2, VIEWPORT_VRS_MAX=3
- `ViewportVRSUpdateMode`: VIEWPORT_VRS_UPDATE_DISABLED=0, VIEWPORT_VRS_UPDATE_ONCE=1, VIEWPORT_VRS_UPDATE_ALWAYS=2, VIEWPORT_VRS_UPDATE_MAX=3
- `SkyMode`: SKY_MODE_AUTOMATIC=0, SKY_MODE_QUALITY=1, SKY_MODE_INCREMENTAL=2, SKY_MODE_REALTIME=3
- `CompositorEffectFlags`: COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR=1, COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH=2, COMPOSITOR_EFFECT_FLAG_NEEDS_MOTION_VECTORS=4, COMPOSITOR_EFFECT_FLAG_NEEDS_ROUGHNESS=8, COMPOSITOR_EFFECT_FLAG_NEEDS_SEPARATE_SPECULAR=16
- `CompositorEffectCallbackType`: COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_OPAQUE=0, COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_OPAQUE=1, COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_SKY=2, COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT=3, COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_TRANSPARENT=4, COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY=-1
- `EnvironmentBG`: ENV_BG_CLEAR_COLOR=0, ENV_BG_COLOR=1, ENV_BG_SKY=2, ENV_BG_CANVAS=3, ENV_BG_KEEP=4, ENV_BG_CAMERA_FEED=5, ENV_BG_MAX=6
- `EnvironmentAmbientSource`: ENV_AMBIENT_SOURCE_BG=0, ENV_AMBIENT_SOURCE_DISABLED=1, ENV_AMBIENT_SOURCE_COLOR=2, ENV_AMBIENT_SOURCE_SKY=3
- `EnvironmentReflectionSource`: ENV_REFLECTION_SOURCE_BG=0, ENV_REFLECTION_SOURCE_DISABLED=1, ENV_REFLECTION_SOURCE_SKY=2
- `EnvironmentGlowBlendMode`: ENV_GLOW_BLEND_MODE_ADDITIVE=0, ENV_GLOW_BLEND_MODE_SCREEN=1, ENV_GLOW_BLEND_MODE_SOFTLIGHT=2, ENV_GLOW_BLEND_MODE_REPLACE=3, ENV_GLOW_BLEND_MODE_MIX=4
- `EnvironmentFogMode`: ENV_FOG_MODE_EXPONENTIAL=0, ENV_FOG_MODE_DEPTH=1
- `EnvironmentToneMapper`: ENV_TONE_MAPPER_LINEAR=0, ENV_TONE_MAPPER_REINHARD=1, ENV_TONE_MAPPER_FILMIC=2, ENV_TONE_MAPPER_ACES=3, ENV_TONE_MAPPER_AGX=4
- `EnvironmentSSRRoughnessQuality`: ENV_SSR_ROUGHNESS_QUALITY_DISABLED=0, ENV_SSR_ROUGHNESS_QUALITY_LOW=1, ENV_SSR_ROUGHNESS_QUALITY_MEDIUM=2, ENV_SSR_ROUGHNESS_QUALITY_HIGH=3
- `EnvironmentSSAOQuality`: ENV_SSAO_QUALITY_VERY_LOW=0, ENV_SSAO_QUALITY_LOW=1, ENV_SSAO_QUALITY_MEDIUM=2, ENV_SSAO_QUALITY_HIGH=3, ENV_SSAO_QUALITY_ULTRA=4
- `EnvironmentSSILQuality`: ENV_SSIL_QUALITY_VERY_LOW=0, ENV_SSIL_QUALITY_LOW=1, ENV_SSIL_QUALITY_MEDIUM=2, ENV_SSIL_QUALITY_HIGH=3, ENV_SSIL_QUALITY_ULTRA=4
- `EnvironmentSDFGIYScale`: ENV_SDFGI_Y_SCALE_50_PERCENT=0, ENV_SDFGI_Y_SCALE_75_PERCENT=1, ENV_SDFGI_Y_SCALE_100_PERCENT=2
- `EnvironmentSDFGIRayCount`: ENV_SDFGI_RAY_COUNT_4=0, ENV_SDFGI_RAY_COUNT_8=1, ENV_SDFGI_RAY_COUNT_16=2, ENV_SDFGI_RAY_COUNT_32=3, ENV_SDFGI_RAY_COUNT_64=4, ENV_SDFGI_RAY_COUNT_96=5, ENV_SDFGI_RAY_COUNT_128=6, ENV_SDFGI_RAY_COUNT_MAX=7
- `EnvironmentSDFGIFramesToConverge`: ENV_SDFGI_CONVERGE_IN_5_FRAMES=0, ENV_SDFGI_CONVERGE_IN_10_FRAMES=1, ENV_SDFGI_CONVERGE_IN_15_FRAMES=2, ENV_SDFGI_CONVERGE_IN_20_FRAMES=3, ENV_SDFGI_CONVERGE_IN_25_FRAMES=4, ENV_SDFGI_CONVERGE_IN_30_FRAMES=5, ENV_SDFGI_CONVERGE_MAX=6
- `EnvironmentSDFGIFramesToUpdateLight`: ENV_SDFGI_UPDATE_LIGHT_IN_1_FRAME=0, ENV_SDFGI_UPDATE_LIGHT_IN_2_FRAMES=1, ENV_SDFGI_UPDATE_LIGHT_IN_4_FRAMES=2, ENV_SDFGI_UPDATE_LIGHT_IN_8_FRAMES=3, ENV_SDFGI_UPDATE_LIGHT_IN_16_FRAMES=4, ENV_SDFGI_UPDATE_LIGHT_MAX=5
- `SubSurfaceScatteringQuality`: SUB_SURFACE_SCATTERING_QUALITY_DISABLED=0, SUB_SURFACE_SCATTERING_QUALITY_LOW=1, SUB_SURFACE_SCATTERING_QUALITY_MEDIUM=2, SUB_SURFACE_SCATTERING_QUALITY_HIGH=3
- `DOFBokehShape`: DOF_BOKEH_BOX=0, DOF_BOKEH_HEXAGON=1, DOF_BOKEH_CIRCLE=2
- `DOFBlurQuality`: DOF_BLUR_QUALITY_VERY_LOW=0, DOF_BLUR_QUALITY_LOW=1, DOF_BLUR_QUALITY_MEDIUM=2, DOF_BLUR_QUALITY_HIGH=3
- `InstanceType`: INSTANCE_NONE=0, INSTANCE_MESH=1, INSTANCE_MULTIMESH=2, INSTANCE_PARTICLES=3, INSTANCE_PARTICLES_COLLISION=4, INSTANCE_LIGHT=5, INSTANCE_REFLECTION_PROBE=6, INSTANCE_DECAL=7, INSTANCE_VOXEL_GI=8, INSTANCE_LIGHTMAP=9, INSTANCE_OCCLUDER=10, INSTANCE_VISIBLITY_NOTIFIER=11, INSTANCE_FOG_VOLUME=12, INSTANCE_MAX=13, INSTANCE_GEOMETRY_MASK=14
- `InstanceFlags`: INSTANCE_FLAG_USE_BAKED_LIGHT=0, INSTANCE_FLAG_USE_DYNAMIC_GI=1, INSTANCE_FLAG_DRAW_NEXT_FRAME_IF_VISIBLE=2, INSTANCE_FLAG_IGNORE_OCCLUSION_CULLING=3, INSTANCE_FLAG_MAX=4
- `ShadowCastingSetting`: SHADOW_CASTING_SETTING_OFF=0, SHADOW_CASTING_SETTING_ON=1, SHADOW_CASTING_SETTING_DOUBLE_SIDED=2, SHADOW_CASTING_SETTING_SHADOWS_ONLY=3
- `VisibilityRangeFadeMode`: VISIBILITY_RANGE_FADE_DISABLED=0, VISIBILITY_RANGE_FADE_SELF=1, VISIBILITY_RANGE_FADE_DEPENDENCIES=2
- `BakeChannels`: BAKE_CHANNEL_ALBEDO_ALPHA=0, BAKE_CHANNEL_NORMAL=1, BAKE_CHANNEL_ORM=2, BAKE_CHANNEL_EMISSION=3
- `CanvasTextureChannel`: CANVAS_TEXTURE_CHANNEL_DIFFUSE=0, CANVAS_TEXTURE_CHANNEL_NORMAL=1, CANVAS_TEXTURE_CHANNEL_SPECULAR=2
- `NinePatchAxisMode`: NINE_PATCH_STRETCH=0, NINE_PATCH_TILE=1, NINE_PATCH_TILE_FIT=2
- `CanvasItemTextureFilter`: CANVAS_ITEM_TEXTURE_FILTER_DEFAULT=0, CANVAS_ITEM_TEXTURE_FILTER_NEAREST=1, CANVAS_ITEM_TEXTURE_FILTER_LINEAR=2, CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS=3, CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS=4, CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC=5, CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC=6, CANVAS_ITEM_TEXTURE_FILTER_MAX=7
- `CanvasItemTextureRepeat`: CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT=0, CANVAS_ITEM_TEXTURE_REPEAT_DISABLED=1, CANVAS_ITEM_TEXTURE_REPEAT_ENABLED=2, CANVAS_ITEM_TEXTURE_REPEAT_MIRROR=3, CANVAS_ITEM_TEXTURE_REPEAT_MAX=4
- `CanvasGroupMode`: CANVAS_GROUP_MODE_DISABLED=0, CANVAS_GROUP_MODE_CLIP_ONLY=1, CANVAS_GROUP_MODE_CLIP_AND_DRAW=2, CANVAS_GROUP_MODE_TRANSPARENT=3
- `CanvasLightMode`: CANVAS_LIGHT_MODE_POINT=0, CANVAS_LIGHT_MODE_DIRECTIONAL=1
- `CanvasLightBlendMode`: CANVAS_LIGHT_BLEND_MODE_ADD=0, CANVAS_LIGHT_BLEND_MODE_SUB=1, CANVAS_LIGHT_BLEND_MODE_MIX=2
- `CanvasLightShadowFilter`: CANVAS_LIGHT_FILTER_NONE=0, CANVAS_LIGHT_FILTER_PCF5=1, CANVAS_LIGHT_FILTER_PCF13=2, CANVAS_LIGHT_FILTER_MAX=3
- `CanvasOccluderPolygonCullMode`: CANVAS_OCCLUDER_POLYGON_CULL_DISABLED=0, CANVAS_OCCLUDER_POLYGON_CULL_CLOCKWISE=1, CANVAS_OCCLUDER_POLYGON_CULL_COUNTER_CLOCKWISE=2
- `GlobalShaderParameterType`: GLOBAL_VAR_TYPE_BOOL=0, GLOBAL_VAR_TYPE_BVEC2=1, GLOBAL_VAR_TYPE_BVEC3=2, GLOBAL_VAR_TYPE_BVEC4=3, GLOBAL_VAR_TYPE_INT=4, GLOBAL_VAR_TYPE_IVEC2=5, GLOBAL_VAR_TYPE_IVEC3=6, GLOBAL_VAR_TYPE_IVEC4=7, GLOBAL_VAR_TYPE_RECT2I=8, GLOBAL_VAR_TYPE_UINT=9, GLOBAL_VAR_TYPE_UVEC2=10, GLOBAL_VAR_TYPE_UVEC3=11, GLOBAL_VAR_TYPE_UVEC4=12, GLOBAL_VAR_TYPE_FLOAT=13, GLOBAL_VAR_TYPE_VEC2=14, GLOBAL_VAR_TYPE_VEC3=15, GLOBAL_VAR_TYPE_VEC4=16, GLOBAL_VAR_TYPE_COLOR=17, GLOBAL_VAR_TYPE_RECT2=18, GLOBAL_VAR_TYPE_MAT2=19, GLOBAL_VAR_TYPE_MAT3=20, GLOBAL_VAR_TYPE_MAT4=21, GLOBAL_VAR_TYPE_TRANSFORM_2D=22, GLOBAL_VAR_TYPE_TRANSFORM=23, GLOBAL_VAR_TYPE_SAMPLER2D=24, GLOBAL_VAR_TYPE_SAMPLER2DARRAY=25, GLOBAL_VAR_TYPE_SAMPLER3D=26, GLOBAL_VAR_TYPE_SAMPLERCUBE=27, GLOBAL_VAR_TYPE_SAMPLEREXT=28, GLOBAL_VAR_TYPE_MAX=29
- `RenderingInfo`: RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME=0, RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME=1, RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME=2, RENDERING_INFO_TEXTURE_MEM_USED=3, RENDERING_INFO_BUFFER_MEM_USED=4, RENDERING_INFO_VIDEO_MEM_USED=5, RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS=6, RENDERING_INFO_PIPELINE_COMPILATIONS_MESH=7, RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE=8, RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW=9, RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION=10
- `PipelineSource`: PIPELINE_SOURCE_CANVAS=0, PIPELINE_SOURCE_MESH=1, PIPELINE_SOURCE_SURFACE=2, PIPELINE_SOURCE_DRAW=3, PIPELINE_SOURCE_SPECIALIZATION=4, PIPELINE_SOURCE_MAX=5
- `SplashStretchMode`: SPLASH_STRETCH_MODE_DISABLED=0, SPLASH_STRETCH_MODE_KEEP=1, SPLASH_STRETCH_MODE_KEEP_WIDTH=2, SPLASH_STRETCH_MODE_KEEP_HEIGHT=3, SPLASH_STRETCH_MODE_COVER=4, SPLASH_STRETCH_MODE_IGNORE=5
- `Features`: FEATURE_SHADERS=0, FEATURE_MULTITHREADED=1

**Signals:** `frame_pre_draw()`, `frame_post_draw()`

## `ResourceLoader` : `Object` `[instantiable]`

**Enums:**
- `ThreadLoadStatus`: THREAD_LOAD_INVALID_RESOURCE=0, THREAD_LOAD_IN_PROGRESS=1, THREAD_LOAD_FAILED=2, THREAD_LOAD_LOADED=3
- `CacheMode`: CACHE_MODE_IGNORE=0, CACHE_MODE_REUSE=1, CACHE_MODE_REPLACE=2, CACHE_MODE_IGNORE_DEEP=3, CACHE_MODE_REPLACE_DEEP=4

## `ResourceSaver` : `Object` `[instantiable]`

**Enums:**
- `SaverFlags`: FLAG_NONE=0, FLAG_RELATIVE_PATHS=1, FLAG_BUNDLE_RESOURCES=2, FLAG_CHANGE_PATH=4, FLAG_OMIT_EDITOR_PROPERTIES=8, FLAG_SAVE_BIG_ENDIAN=16, FLAG_COMPRESS=32, FLAG_REPLACE_SUBRESOURCE_PATHS=64

## `ResourceUID` : `Object` `[abstract/singleton]`

## `SocketServer` : `RefCounted` `[abstract/singleton]`

## `TCPServer` : `SocketServer` `[instantiable]`

## `TextServer` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `FontAntialiasing`: FONT_ANTIALIASING_NONE=0, FONT_ANTIALIASING_GRAY=1, FONT_ANTIALIASING_LCD=2
- `FontLCDSubpixelLayout`: FONT_LCD_SUBPIXEL_LAYOUT_NONE=0, FONT_LCD_SUBPIXEL_LAYOUT_HRGB=1, FONT_LCD_SUBPIXEL_LAYOUT_HBGR=2, FONT_LCD_SUBPIXEL_LAYOUT_VRGB=3, FONT_LCD_SUBPIXEL_LAYOUT_VBGR=4, FONT_LCD_SUBPIXEL_LAYOUT_MAX=5
- `Direction`: DIRECTION_AUTO=0, DIRECTION_LTR=1, DIRECTION_RTL=2, DIRECTION_INHERITED=3
- `Orientation`: ORIENTATION_HORIZONTAL=0, ORIENTATION_VERTICAL=1
- `JustificationFlag`: JUSTIFICATION_NONE=0, JUSTIFICATION_KASHIDA=1, JUSTIFICATION_WORD_BOUND=2, JUSTIFICATION_TRIM_EDGE_SPACES=4, JUSTIFICATION_AFTER_LAST_TAB=8, JUSTIFICATION_CONSTRAIN_ELLIPSIS=16, JUSTIFICATION_SKIP_LAST_LINE=32, JUSTIFICATION_SKIP_LAST_LINE_WITH_VISIBLE_CHARS=64, JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE=128
- `AutowrapMode`: AUTOWRAP_OFF=0, AUTOWRAP_ARBITRARY=1, AUTOWRAP_WORD=2, AUTOWRAP_WORD_SMART=3
- `LineBreakFlag`: BREAK_NONE=0, BREAK_MANDATORY=1, BREAK_WORD_BOUND=2, BREAK_GRAPHEME_BOUND=4, BREAK_ADAPTIVE=8, BREAK_TRIM_EDGE_SPACES=16, BREAK_TRIM_INDENT=32, BREAK_TRIM_START_EDGE_SPACES=64, BREAK_TRIM_END_EDGE_SPACES=128
- `VisibleCharactersBehavior`: VC_CHARS_BEFORE_SHAPING=0, VC_CHARS_AFTER_SHAPING=1, VC_GLYPHS_AUTO=2, VC_GLYPHS_LTR=3, VC_GLYPHS_RTL=4
- `OverrunBehavior`: OVERRUN_NO_TRIMMING=0, OVERRUN_TRIM_CHAR=1, OVERRUN_TRIM_WORD=2, OVERRUN_TRIM_ELLIPSIS=3, OVERRUN_TRIM_WORD_ELLIPSIS=4, OVERRUN_TRIM_ELLIPSIS_FORCE=5, OVERRUN_TRIM_WORD_ELLIPSIS_FORCE=6
- `TextOverrunFlag`: OVERRUN_NO_TRIM=0, OVERRUN_TRIM=1, OVERRUN_TRIM_WORD_ONLY=2, OVERRUN_ADD_ELLIPSIS=4, OVERRUN_ENFORCE_ELLIPSIS=8, OVERRUN_JUSTIFICATION_AWARE=16, OVERRUN_SHORT_STRING_ELLIPSIS=32
- `GraphemeFlag`: GRAPHEME_IS_VALID=1, GRAPHEME_IS_RTL=2, GRAPHEME_IS_VIRTUAL=4, GRAPHEME_IS_SPACE=8, GRAPHEME_IS_BREAK_HARD=16, GRAPHEME_IS_BREAK_SOFT=32, GRAPHEME_IS_TAB=64, GRAPHEME_IS_ELONGATION=128, GRAPHEME_IS_PUNCTUATION=256, GRAPHEME_IS_UNDERSCORE=512, GRAPHEME_IS_CONNECTED=1024, GRAPHEME_IS_SAFE_TO_INSERT_TATWEEL=2048, GRAPHEME_IS_EMBEDDED_OBJECT=4096, GRAPHEME_IS_SOFT_HYPHEN=8192
- `Hinting`: HINTING_NONE=0, HINTING_LIGHT=1, HINTING_NORMAL=2
- `SubpixelPositioning`: SUBPIXEL_POSITIONING_DISABLED=0, SUBPIXEL_POSITIONING_AUTO=1, SUBPIXEL_POSITIONING_ONE_HALF=2, SUBPIXEL_POSITIONING_ONE_QUARTER=3, SUBPIXEL_POSITIONING_ONE_HALF_MAX_SIZE=20, SUBPIXEL_POSITIONING_ONE_QUARTER_MAX_SIZE=16
- `Feature`: FEATURE_SIMPLE_LAYOUT=1, FEATURE_BIDI_LAYOUT=2, FEATURE_VERTICAL_LAYOUT=4, FEATURE_SHAPING=8, FEATURE_KASHIDA_JUSTIFICATION=16, FEATURE_BREAK_ITERATORS=32, FEATURE_FONT_BITMAP=64, FEATURE_FONT_DYNAMIC=128, FEATURE_FONT_MSDF=256, FEATURE_FONT_SYSTEM=512, FEATURE_FONT_VARIABLE=1024, FEATURE_CONTEXT_SENSITIVE_CASE_CONVERSION=2048, FEATURE_USE_SUPPORT_DATA=4096, FEATURE_UNICODE_IDENTIFIERS=8192, FEATURE_UNICODE_SECURITY=16384
- `ContourPointTag`: CONTOUR_CURVE_TAG_ON=1, CONTOUR_CURVE_TAG_OFF_CONIC=0, CONTOUR_CURVE_TAG_OFF_CUBIC=2
- `SpacingType`: SPACING_GLYPH=0, SPACING_SPACE=1, SPACING_TOP=2, SPACING_BOTTOM=3, SPACING_MAX=4
- `FontStyle`: FONT_BOLD=1, FONT_ITALIC=2, FONT_FIXED_WIDTH=4
- `StructuredTextParser`: STRUCTURED_TEXT_DEFAULT=0, STRUCTURED_TEXT_URI=1, STRUCTURED_TEXT_FILE=2, STRUCTURED_TEXT_EMAIL=3, STRUCTURED_TEXT_LIST=4, STRUCTURED_TEXT_GDSCRIPT=5, STRUCTURED_TEXT_CUSTOM=6
- `FixedSizeScaleMode`: FIXED_SIZE_SCALE_DISABLE=0, FIXED_SIZE_SCALE_INTEGER_ONLY=1, FIXED_SIZE_SCALE_ENABLED=2

## `TextServerAdvanced` : `TextServerExtension` `[instantiable]`

## `TextServerDummy` : `TextServerExtension` `[instantiable]`

## `TextServerExtension` : `TextServer` `[instantiable]`

## `TextServerManager` : `Object` `[instantiable]`

**Signals:** `interface_added(interface_name: StringName)`, `interface_removed(interface_name: StringName)`

## `TextureStreaming` : `Object` `[instantiable]`

**Properties:**
- `min_lod_override`: `int` = `-1`
- `max_lod_override`: `int` = `-1`
- `memory_budget_mb_override`: `int` = `4294967295`

**Signals:** `flush_completed()`

## `ThemeDB` : `Object` `[instantiable]`

**Properties:**
- `fallback_base_scale`: `float` = `1.0`
- `fallback_font_size`: `int` = `16`

**Signals:** `fallback_changed()`

## `Time` : `Object` `[instantiable]`

**Enums:**
- `Month`: MONTH_JANUARY=1, MONTH_FEBRUARY=2, MONTH_MARCH=3, MONTH_APRIL=4, MONTH_MAY=5, MONTH_JUNE=6, MONTH_JULY=7, MONTH_AUGUST=8, MONTH_SEPTEMBER=9, MONTH_OCTOBER=10, MONTH_NOVEMBER=11, MONTH_DECEMBER=12
- `Weekday`: WEEKDAY_SUNDAY=0, WEEKDAY_MONDAY=1, WEEKDAY_TUESDAY=2, WEEKDAY_WEDNESDAY=3, WEEKDAY_THURSDAY=4, WEEKDAY_FRIDAY=5, WEEKDAY_SATURDAY=6

## `TranslationServer` : `Object` `[instantiable]`

**Properties:**
- `pseudolocalization_enabled`: `bool` = `false`

## `UDPServer` : `RefCounted` `[instantiable]`

**Properties:**
- `max_pending_connections`: `int` = `16`

## `UDSServer` : `SocketServer` `[instantiable]`

## `WorkerThreadPool` : `Object` `[abstract/singleton]`

## `XRServer` : `Object` `[instantiable]`

**Properties:**
- `world_scale`: `float`
- `world_origin`: `Vector3`
- `camera_locked_to_origin`: `bool`
- `primary_interface`: `Object`

**Enums:**
- `TrackerType`: TRACKER_CAMERA=1, TRACKER_CONTROLLER=2, TRACKER_BASESTATION=4, TRACKER_ANCHOR=8, TRACKER_HAND=16, TRACKER_BODY=32, TRACKER_FACE=64, TRACKER_ANY_KNOWN=127, TRACKER_UNKNOWN=128, TRACKER_ANY=255, TRACKER_HEAD=1
- `RotationMode`: RESET_FULL_ROTATION=0, RESET_BUT_KEEP_TILT=1, DONT_RESET_ROTATION=2

**Signals:** `reference_frame_changed()`, `interface_added(interface_name: StringName)`, `interface_removed(interface_name: StringName)`, `tracker_added(tracker_name: StringName, type: int)`, `tracker_updated(tracker_name: StringName, type: int)`, `tracker_removed(tracker_name: StringName, type: int)`, `world_origin_changed()`

