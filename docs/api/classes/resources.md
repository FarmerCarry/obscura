# Runtime ClassDB Reference: Core Resources & Data Types (`resources`)

Resource, PackedScene, Script, GDScript, Theme, StyleBox, Font, Curve, Gradient, Noise, InputEvent, AStar, and utility objects. (**282** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## `AESContext` : `RefCounted` `[instantiable]`

**Enums:**
- `Mode`: MODE_ECB_ENCRYPT=0, MODE_ECB_DECRYPT=1, MODE_CBC_ENCRYPT=2, MODE_CBC_DECRYPT=3, MODE_MAX=4

## `AStar2D` : `RefCounted` `[instantiable]`

**Properties:**
- `neighbor_filter_enabled`: `bool` = `false`

## `AStar3D` : `RefCounted` `[instantiable]`

**Properties:**
- `neighbor_filter_enabled`: `bool` = `false`

## `AStarGrid2D` : `RefCounted` `[instantiable]`

**Properties:**
- `region`: `Rect2i` = `Rect2i(0, 0, 0, 0)`
- `size`: `Vector2i` = `Vector2i(0, 0)`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `cell_size`: `Vector2` = `Vector2(1, 1)`
- `cell_shape`: `int enum(Square,IsometricRight,IsometricDown)` = `0`
- `jumping_enabled`: `bool` = `false`
- `default_compute_heuristic`: `int enum(Euclidean,Manhattan,Octile,Chebyshev)` = `0`
- `default_estimate_heuristic`: `int enum(Euclidean,Manhattan,Octile,Chebyshev)` = `0`
- `diagonal_mode`: `int enum(Always,Never,At Least One Walkable,Only If No Obstacles)` = `0`

**Enums:**
- `Heuristic`: HEURISTIC_EUCLIDEAN=0, HEURISTIC_MANHATTAN=1, HEURISTIC_OCTILE=2, HEURISTIC_CHEBYSHEV=3, HEURISTIC_MAX=4
- `DiagonalMode`: DIAGONAL_MODE_ALWAYS=0, DIAGONAL_MODE_NEVER=1, DIAGONAL_MODE_AT_LEAST_ONE_WALKABLE=2, DIAGONAL_MODE_ONLY_IF_NO_OBSTACLES=3, DIAGONAL_MODE_MAX=4
- `CellShape`: CELL_SHAPE_SQUARE=0, CELL_SHAPE_ISOMETRIC_RIGHT=1, CELL_SHAPE_ISOMETRIC_DOWN=2, CELL_SHAPE_MAX=3

## `BitMap` : `Resource` `[instantiable]`

## `ButtonGroup` : `Resource` `[instantiable]`

**Properties:**
- `allow_unpress`: `bool` = `false`

**Signals:** `pressed(button: BaseButton)`

## `CameraFeed` : `RefCounted` `[instantiable]`

**Properties:**
- `feed_is_active`: `bool` = `false`
- `feed_transform`: `Transform2D` = `Transform2D(1, 0, 0, -1, 0, 1)`
- `formats`: `Array` = `[]`

**Enums:**
- `FeedDataType`: FEED_NOIMAGE=0, FEED_RGB=1, FEED_YCBCR=2, FEED_YCBCR_SEP=3, FEED_EXTERNAL=4
- `FeedPosition`: FEED_UNSPECIFIED=0, FEED_FRONT=1, FEED_BACK=2

**Signals:** `frame_changed()`, `format_changed()`

## `CharFXTransform` : `RefCounted` `[instantiable]`

**Properties:**
- `transform`: `Transform2D` = `Transform2D(1, 0, 0, 1, 0, 0)`
- `range`: `Vector2i` = `Vector2i(0, 0)`
- `elapsed_time`: `float` = `0.0`
- `visible`: `bool` = `true`
- `outline`: `bool` = `false`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `color`: `Color` = `Color(0, 0, 0, 1)`
- `env`: `Dictionary` = `{}`
- `glyph_index`: `int` = `0`
- `glyph_count`: `int` = `0`
- `glyph_flags`: `int` = `0`
- `relative_index`: `int` = `0`
- `font`: `RID` = `RID()`

## `CodeHighlighter` : `SyntaxHighlighter` `[instantiable]`

**Properties:**
- `number_color`: `Color` = `Color(0, 0, 0, 1)`
- `symbol_color`: `Color` = `Color(0, 0, 0, 1)`
- `function_color`: `Color` = `Color(0, 0, 0, 1)`
- `member_variable_color`: `Color` = `Color(0, 0, 0, 1)`
- `keyword_colors`: `Dictionary` = `{}`
- `member_keyword_colors`: `Dictionary` = `{}`
- `color_regions`: `Dictionary` = `{}`

## `ColorPalette` : `Resource` `[instantiable]`

**Properties:**
- `colors`: `PackedColorArray` = `PackedColorArray()`

## `ConfigFile` : `RefCounted` `[instantiable]`

## `Crypto` : `RefCounted` `[instantiable]`

## `CryptoKey` : `Resource` `[instantiable]`

## `Curve` : `Resource` `[instantiable]`

**Properties:**
- `min_domain`: `float` = `0.0`
- `max_domain`: `float` = `1.0`
- `min_value`: `float` = `0.0`
- `max_value`: `float` = `1.0`
- `bake_resolution`: `int` = `100`
- `point_count`: `int` = `0`

**Enums:**
- `TangentMode`: TANGENT_FREE=0, TANGENT_LINEAR=1, TANGENT_MODE_COUNT=2

**Signals:** `range_changed()`, `domain_changed()`

## `Curve2D` : `Resource` `[instantiable]`

**Properties:**
- `bake_interval`: `float` = `5.0`
- `point_count`: `int` = `0`

## `Curve3D` : `Resource` `[instantiable]`

**Properties:**
- `closed`: `bool` = `false`
- `bake_interval`: `float` = `0.2`
- `point_count`: `int` = `0`
- `up_vector_enabled`: `bool` = `true`

## `DirAccess` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `include_navigational`: `bool`
- `include_hidden`: `bool`

## `ENetConnection` : `RefCounted` `[instantiable]`

**Enums:**
- `CompressionMode`: COMPRESS_NONE=0, COMPRESS_RANGE_CODER=1, COMPRESS_FASTLZ=2, COMPRESS_ZLIB=3, COMPRESS_ZSTD=4
- `EventType`: EVENT_ERROR=-1, EVENT_NONE=0, EVENT_CONNECT=1, EVENT_DISCONNECT=2, EVENT_RECEIVE=3
- `HostStatistic`: HOST_TOTAL_SENT_DATA=0, HOST_TOTAL_SENT_PACKETS=1, HOST_TOTAL_RECEIVED_DATA=2, HOST_TOTAL_RECEIVED_PACKETS=3

## `ENetMultiplayerPeer` : `MultiplayerPeer` `[instantiable]`

## `ENetPacketPeer` : `PacketPeer` `[abstract/singleton]`

**Enums:**
- `PeerState`: STATE_DISCONNECTED=0, STATE_CONNECTING=1, STATE_ACKNOWLEDGING_CONNECT=2, STATE_CONNECTION_PENDING=3, STATE_CONNECTION_SUCCEEDED=4, STATE_CONNECTED=5, STATE_DISCONNECT_LATER=6, STATE_DISCONNECTING=7, STATE_ACKNOWLEDGING_DISCONNECT=8, STATE_ZOMBIE=9
- `PeerStatistic`: PEER_PACKET_LOSS=0, PEER_PACKET_LOSS_VARIANCE=1, PEER_PACKET_LOSS_EPOCH=2, PEER_ROUND_TRIP_TIME=3, PEER_ROUND_TRIP_TIME_VARIANCE=4, PEER_LAST_ROUND_TRIP_TIME=5, PEER_LAST_ROUND_TRIP_TIME_VARIANCE=6, PEER_PACKET_THROTTLE=7, PEER_PACKET_THROTTLE_LIMIT=8, PEER_PACKET_THROTTLE_COUNTER=9, PEER_PACKET_THROTTLE_EPOCH=10, PEER_PACKET_THROTTLE_ACCELERATION=11, PEER_PACKET_THROTTLE_DECELERATION=12, PEER_PACKET_THROTTLE_INTERVAL=13

## `EncodedObjectAsID` : `RefCounted` `[instantiable]`

**Properties:**
- `object_id`: `int` = `0`

## `EngineProfiler` : `RefCounted` `[instantiable]`

## `Expression` : `RefCounted` `[instantiable]`

## `FBXDocument` : `GLTFDocument` `[instantiable]`

## `FBXState` : `GLTFState` `[instantiable]`

**Properties:**
- `allow_geometry_helper_nodes`: `bool` = `false`

## `FastNoiseLite` : `Noise` `[instantiable]`

**Properties:**
- `noise_type`: `int enum(Simplex,Simplex Smooth,Cellular,Perlin,Value Cubic,Value)` = `1`
- `seed`: `int` = `0`
- `frequency`: `float` = `0.01`
- `offset`: `Vector3` = `Vector3(0, 0, 0)`
- `fractal_type`: `int enum(None,FBM,Ridged,Ping-Pong)` = `1`
- `fractal_octaves`: `int` = `5`
- `fractal_lacunarity`: `float` = `2.0`
- `fractal_gain`: `float` = `0.5`
- `fractal_weighted_strength`: `float` = `0.0`
- `fractal_ping_pong_strength`: `float` = `2.0`
- `cellular_distance_function`: `int enum(Euclidean,Euclidean Squared,Manhattan,Hybrid)` = `0`
- `cellular_jitter`: `float` = `1.0`
- `cellular_return_type`: `int enum(Cell Value,Distance,Distance2,Distance2Add,Distance2Sub,Distance2Mul,Distance2Div)` = `1`
- `domain_warp_enabled`: `bool` = `false`
- `domain_warp_type`: `int enum(Simplex,Simplex Reduced,Basic Grid)` = `0`
- `domain_warp_amplitude`: `float` = `30.0`
- `domain_warp_frequency`: `float` = `0.05`
- `domain_warp_fractal_type`: `int enum(None,Progressive,Independent)` = `1`
- `domain_warp_fractal_octaves`: `int` = `5`
- `domain_warp_fractal_lacunarity`: `float` = `6.0`
- `domain_warp_fractal_gain`: `float` = `0.5`

**Enums:**
- `NoiseType`: TYPE_VALUE=5, TYPE_VALUE_CUBIC=4, TYPE_PERLIN=3, TYPE_CELLULAR=2, TYPE_SIMPLEX=0, TYPE_SIMPLEX_SMOOTH=1
- `FractalType`: FRACTAL_NONE=0, FRACTAL_FBM=1, FRACTAL_RIDGED=2, FRACTAL_PING_PONG=3
- `CellularDistanceFunction`: DISTANCE_EUCLIDEAN=0, DISTANCE_EUCLIDEAN_SQUARED=1, DISTANCE_MANHATTAN=2, DISTANCE_HYBRID=3
- `CellularReturnType`: RETURN_CELL_VALUE=0, RETURN_DISTANCE=1, RETURN_DISTANCE2=2, RETURN_DISTANCE2_ADD=3, RETURN_DISTANCE2_SUB=4, RETURN_DISTANCE2_MUL=5, RETURN_DISTANCE2_DIV=6
- `DomainWarpType`: DOMAIN_WARP_SIMPLEX=0, DOMAIN_WARP_SIMPLEX_REDUCED=1, DOMAIN_WARP_BASIC_GRID=2
- `DomainWarpFractalType`: DOMAIN_WARP_FRACTAL_NONE=0, DOMAIN_WARP_FRACTAL_PROGRESSIVE=1, DOMAIN_WARP_FRACTAL_INDEPENDENT=2

## `FileAccess` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `big_endian`: `bool`

**Enums:**
- `ModeFlags`: READ=1, WRITE=2, READ_WRITE=3, WRITE_READ=7
- `CompressionMode`: COMPRESSION_FASTLZ=0, COMPRESSION_DEFLATE=1, COMPRESSION_ZSTD=2, COMPRESSION_GZIP=3, COMPRESSION_BROTLI=4
- `UnixPermissionFlags`: UNIX_READ_OWNER=256, UNIX_WRITE_OWNER=128, UNIX_EXECUTE_OWNER=64, UNIX_READ_GROUP=32, UNIX_WRITE_GROUP=16, UNIX_EXECUTE_GROUP=8, UNIX_READ_OTHER=4, UNIX_WRITE_OTHER=2, UNIX_EXECUTE_OTHER=1, UNIX_SET_USER_ID=2048, UNIX_SET_GROUP_ID=1024, UNIX_RESTRICTED_DELETE=512

## `FoldableGroup` : `Resource` `[instantiable]`

**Properties:**
- `allow_folding_all`: `bool` = `false`

**Signals:** `expanded(container: FoldableContainer)`

## `Font` : `Resource` `[abstract/singleton]`

**Properties:**
- `fallbacks`: `Array`

## `FontFile` : `Font` `[instantiable]`

**Properties:**
- `data`: `PackedByteArray` = `PackedByteArray()`
- `generate_mipmaps`: `bool` = `false`
- `disable_embedded_bitmaps`: `bool` = `true`
- `antialiasing`: `int enum(None,Grayscale,LCD Subpixel)` = `1`
- `font_name`: `String` = `""`
- `style_name`: `String` = `""`
- `font_style`: `int flags(Bold,Italic,Fixed Size)` = `0`
- `font_weight`: `int` = `400`
- `font_stretch`: `int` = `100`
- `subpixel_positioning`: `int enum(Disabled,Auto,One Half of a Pixel,One Quarter of a Pixel)` = `1`
- `keep_rounding_remainders`: `bool` = `true`
- `multichannel_signed_distance_field`: `bool` = `false`
- `msdf_pixel_range`: `int` = `16`
- `msdf_size`: `int` = `48`
- `allow_system_fallback`: `bool` = `true`
- `force_autohinter`: `bool` = `false`
- `modulate_color_glyphs`: `bool` = `false`
- `hinting`: `int enum(None,Light,Normal)` = `1`
- `fixed_size`: `int` = `0`
- `fixed_size_scale_mode`: `int` = `0`
- `opentype_feature_overrides`: `Dictionary` = `{}`
- `oversampling`: `float` = `0.0`

## `FontVariation` : `Font` `[instantiable]`

**Properties:**
- `base_font`: `Font`
- `variation_opentype`: `Dictionary` = `{}`
- `variation_face_index`: `int` = `0`
- `variation_embolden`: `float` = `0.0`
- `variation_transform`: `Transform2D` = `Transform2D(1, 0, 0, 1, 0, 0)`
- `opentype_features`: `Dictionary` = `{}`
- `spacing_glyph`: `int` = `0`
- `spacing_space`: `int` = `0`
- `spacing_top`: `int` = `0`
- `spacing_bottom`: `int` = `0`
- `baseline_offset`: `float` = `0.0`
- `palette_index`: `int` = `0`
- `palette_custom_colors`: `PackedColorArray` = `PackedColorArray()`

## `FramebufferCacheRD` : `Object` `[instantiable]`

## `FuzzySearch` : `RefCounted` `[instantiable]`

**Properties:**
- `start_offset`: `int` = `0`
- `max_results`: `int` = `100`
- `max_misses`: `int` = `2`
- `use_exact_tokens`: `bool` = `false`
- `case_sensitive`: `bool` = `false`
- `filter_low_scores`: `bool` = `true`
- `filter_factor`: `float` = `0.1`
- `filter_cutoff`: `float` = `30.0`

## `FuzzySearchMatch` : `RefCounted` `[instantiable]`

**Properties:**
- `target`: `String` = `""`
- `score`: `int` = `0`
- `original_index`: `int` = `-1`

## `GDExtension` : `Resource` `[instantiable]`

**Enums:**
- `InitializationLevel`: INITIALIZATION_LEVEL_CORE=0, INITIALIZATION_LEVEL_SERVERS=1, INITIALIZATION_LEVEL_SCENE=2, INITIALIZATION_LEVEL_EDITOR=3

## `GDScript` : `Script` `[instantiable]`

## `GLTFAccessor` : `Resource` `[instantiable]`

**Properties:**
- `buffer_view`: `int` = `-1`
- `byte_offset`: `int` = `0`
- `component_type`: `int` = `0`
- `normalized`: `bool` = `false`
- `count`: `int` = `0`
- `accessor_type`: `int` = `0`
- `min`: `PackedFloat64Array` = `PackedFloat64Array()`
- `max`: `PackedFloat64Array` = `PackedFloat64Array()`
- `sparse_count`: `int` = `0`
- `sparse_indices_buffer_view`: `int` = `0`
- `sparse_indices_byte_offset`: `int` = `0`
- `sparse_indices_component_type`: `int` = `0`
- `sparse_values_buffer_view`: `int` = `0`
- `sparse_values_byte_offset`: `int` = `0`

**Enums:**
- `GLTFAccessorType`: TYPE_SCALAR=0, TYPE_VEC2=1, TYPE_VEC3=2, TYPE_VEC4=3, TYPE_MAT2=4, TYPE_MAT3=5, TYPE_MAT4=6
- `GLTFComponentType`: COMPONENT_TYPE_NONE=0, COMPONENT_TYPE_SIGNED_BYTE=5120, COMPONENT_TYPE_UNSIGNED_BYTE=5121, COMPONENT_TYPE_SIGNED_SHORT=5122, COMPONENT_TYPE_UNSIGNED_SHORT=5123, COMPONENT_TYPE_SIGNED_INT=5124, COMPONENT_TYPE_UNSIGNED_INT=5125, COMPONENT_TYPE_SINGLE_FLOAT=5126, COMPONENT_TYPE_DOUBLE_FLOAT=5130, COMPONENT_TYPE_HALF_FLOAT=5131, COMPONENT_TYPE_SIGNED_LONG=5134, COMPONENT_TYPE_UNSIGNED_LONG=5135

## `GLTFAnimation` : `Resource` `[instantiable]`

**Properties:**
- `original_name`: `String` = `""`
- `loop`: `bool` = `false`

## `GLTFBufferView` : `Resource` `[instantiable]`

**Properties:**
- `buffer`: `int` = `-1`
- `byte_offset`: `int` = `0`
- `byte_length`: `int` = `0`
- `byte_stride`: `int` = `-1`
- `indices`: `bool` = `false`
- `vertex_attributes`: `bool` = `false`

## `GLTFCamera` : `Resource` `[instantiable]`

**Properties:**
- `perspective`: `bool` = `true`
- `fov`: `float` = `1.3089969`
- `size_mag`: `float` = `0.5`
- `depth_far`: `float` = `4000.0`
- `depth_near`: `float` = `0.05`

## `GLTFDocument` : `Resource` `[instantiable]`

**Properties:**
- `image_format`: `String` = `"PNG"`
- `lossy_quality`: `float` = `0.75`
- `fallback_image_format`: `String` = `"None"`
- `fallback_image_quality`: `float` = `0.25`
- `root_node_mode`: `int` = `0`
- `texture_map_mode`: `int` = `1`
- `visibility_mode`: `int` = `0`

**Enums:**
- `RootNodeMode`: ROOT_NODE_MODE_SINGLE_ROOT=0, ROOT_NODE_MODE_KEEP_ROOT=1, ROOT_NODE_MODE_MULTI_ROOT=2
- `TextureMapMode`: TEXTURE_MAP_MODE_DO_NOT_REMAP=0, TEXTURE_MAP_MODE_REMAP_TO_STANDARD_MATERIAL=1
- `VisibilityMode`: VISIBILITY_MODE_INCLUDE_REQUIRED=0, VISIBILITY_MODE_INCLUDE_OPTIONAL=1, VISIBILITY_MODE_EXCLUDE=2
- `ImportFlags`: IMPORT_FLAG_GENERATE_TANGENT_ARRAYS=8, IMPORT_FLAG_USE_NAMED_SKIN_BINDS=16, IMPORT_FLAG_DISCARD_MESHES_AND_MATERIALS=32, IMPORT_FLAG_FORCE_DISABLE_MESH_COMPRESSION=64

## `GLTFDocumentExtension` : `Resource` `[instantiable]`

## `GLTFDocumentExtensionConvertImporterMesh` : `GLTFDocumentExtension` `[instantiable]`

## `GLTFLight` : `Resource` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `intensity`: `float` = `1.0`
- `light_type`: `String` = `""`
- `range`: `float` = `inf`
- `inner_cone_angle`: `float` = `0.0`
- `outer_cone_angle`: `float` = `0.7853982`

## `GLTFMesh` : `Resource` `[instantiable]`

**Properties:**
- `original_name`: `String` = `""`
- `mesh`: `Object`
- `blend_weights`: `PackedFloat32Array` = `PackedFloat32Array()`
- `instance_materials`: `Array` = `[]`

## `GLTFNode` : `Resource` `[instantiable]`

**Properties:**
- `original_name`: `String` = `""`
- `parent`: `int` = `-1`
- `height`: `int` = `-1`
- `xform`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `mesh`: `int` = `-1`
- `camera`: `int` = `-1`
- `skin`: `int` = `-1`
- `skeleton`: `int` = `-1`
- `position`: `Vector3` = `Vector3(0, 0, 0)`
- `rotation`: `Quaternion` = `Quaternion(0, 0, 0, 1)`
- `scale`: `Vector3` = `Vector3(1, 1, 1)`
- `children`: `PackedInt32Array` = `PackedInt32Array()`
- `light`: `int` = `-1`
- `visible`: `bool` = `true`

## `GLTFObjectModelProperty` : `RefCounted` `[instantiable]`

**Properties:**
- `gltf_to_godot_expression`: `Expression`
- `godot_to_gltf_expression`: `Expression`
- `node_paths`: `Array` = `[]`
- `object_model_type`: `int` = `0`
- `json_pointers`: `PackedStringArray` = `[]`
- `variant_type`: `int` = `0`

**Enums:**
- `GLTFObjectModelType`: GLTF_OBJECT_MODEL_TYPE_UNKNOWN=0, GLTF_OBJECT_MODEL_TYPE_BOOL=1, GLTF_OBJECT_MODEL_TYPE_FLOAT=2, GLTF_OBJECT_MODEL_TYPE_FLOAT_ARRAY=3, GLTF_OBJECT_MODEL_TYPE_FLOAT2=4, GLTF_OBJECT_MODEL_TYPE_FLOAT3=5, GLTF_OBJECT_MODEL_TYPE_FLOAT4=6, GLTF_OBJECT_MODEL_TYPE_FLOAT2X2=7, GLTF_OBJECT_MODEL_TYPE_FLOAT3X3=8, GLTF_OBJECT_MODEL_TYPE_FLOAT4X4=9, GLTF_OBJECT_MODEL_TYPE_INT=10

## `GLTFPhysicsBody` : `Resource` `[instantiable]`

**Properties:**
- `body_type`: `String` = `"rigid"`
- `mass`: `float` = `1.0`
- `linear_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `angular_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `center_of_mass`: `Vector3` = `Vector3(0, 0, 0)`
- `inertia_diagonal`: `Vector3` = `Vector3(0, 0, 0)`
- `inertia_orientation`: `Quaternion` = `Quaternion(0, 0, 0, 1)`
- `inertia_tensor`: `Basis` = `Basis(0, 0, 0, 0, 0, 0, 0, 0, 0)`

## `GLTFPhysicsShape` : `Resource` `[instantiable]`

**Properties:**
- `shape_type`: `String` = `""`
- `size`: `Vector3` = `Vector3(1, 1, 1)`
- `radius`: `float` = `0.5`
- `height`: `float` = `2.0`
- `is_trigger`: `bool` = `false`
- `mesh_index`: `int` = `-1`
- `importer_mesh`: `ImporterMesh`

## `GLTFSkeleton` : `Resource` `[instantiable]`

**Properties:**
- `joints`: `PackedInt32Array` = `PackedInt32Array()`
- `roots`: `PackedInt32Array` = `PackedInt32Array()`

## `GLTFSkin` : `Resource` `[instantiable]`

**Properties:**
- `skin_root`: `int` = `-1`
- `joints_original`: `PackedInt32Array` = `PackedInt32Array()`
- `joints`: `PackedInt32Array` = `PackedInt32Array()`
- `non_joints`: `PackedInt32Array` = `PackedInt32Array()`
- `roots`: `PackedInt32Array` = `PackedInt32Array()`
- `skeleton`: `int` = `-1`
- `godot_skin`: `Skin`

## `GLTFSpecGloss` : `Resource` `[instantiable]`

**Properties:**
- `diffuse_img`: `Object`
- `diffuse_factor`: `Color` = `Color(1, 1, 1, 1)`
- `gloss_factor`: `float` = `1.0`
- `specular_factor`: `Color` = `Color(1, 1, 1, 1)`
- `spec_gloss_img`: `Object`

## `GLTFState` : `Resource` `[instantiable]`

**Properties:**
- `json`: `Dictionary` = `{}`
- `major_version`: `int` = `0`
- `minor_version`: `int` = `0`
- `copyright`: `String` = `""`
- `glb_data`: `PackedByteArray` = `PackedByteArray()`
- `use_named_skin_binds`: `bool` = `false`
- `buffers`: `Array` = `[]`
- `scene_name`: `String` = `""`
- `base_path`: `String` = `""`
- `filename`: `String` = `""`
- `root_nodes`: `PackedInt32Array` = `PackedInt32Array()`
- `create_animations`: `bool` = `true`
- `import_as_skeleton_bones`: `bool` = `false`
- `handle_binary_image_mode`: `int enum(Discard All Textures,Extract Textures,Embed as Basis Universal,Embed as Uncompressed)` = `1`
- `bake_fps`: `float` = `30.0`

**Enums:**
- `HandleBinaryImageMode`: HANDLE_BINARY_IMAGE_MODE_DISCARD_TEXTURES=0, HANDLE_BINARY_IMAGE_MODE_EXTRACT_TEXTURES=1, HANDLE_BINARY_IMAGE_MODE_EMBED_AS_BASISU=2, HANDLE_BINARY_IMAGE_MODE_EMBED_AS_UNCOMPRESSED=3

## `GLTFTexture` : `Resource` `[instantiable]`

**Properties:**
- `src_image`: `int` = `-1`
- `sampler`: `int` = `-1`

## `GLTFTextureSampler` : `Resource` `[instantiable]`

**Properties:**
- `mag_filter`: `int` = `9729`
- `min_filter`: `int` = `9987`
- `wrap_s`: `int` = `10497`
- `wrap_t`: `int` = `10497`

## `GodotInstance` : `Object` `[abstract/singleton]`

## `Gradient` : `Resource` `[instantiable]`

**Properties:**
- `interpolation_mode`: `int enum(Linear,Constant,Cubic)` = `0`
- `interpolation_color_space`: `int enum(sRGB,Linear sRGB,Oklab)` = `0`
- `offsets`: `PackedFloat32Array` = `PackedFloat32Array(0, 1)`
- `colors`: `PackedColorArray` = `PackedColorArray(0, 0, 0, 1, 1, 1, 1, 1)`

**Enums:**
- `InterpolationMode`: GRADIENT_INTERPOLATE_LINEAR=0, GRADIENT_INTERPOLATE_CONSTANT=1, GRADIENT_INTERPOLATE_CUBIC=2
- `ColorSpace`: GRADIENT_COLOR_SPACE_SRGB=0, GRADIENT_COLOR_SPACE_LINEAR_SRGB=1, GRADIENT_COLOR_SPACE_OKLAB=2

## `HMACContext` : `RefCounted` `[instantiable]`

## `HTTPClient` : `RefCounted` `[instantiable]`

**Properties:**
- `blocking_mode_enabled`: `bool` = `false`
- `read_chunk_size`: `int` = `65536`

**Enums:**
- `Method`: METHOD_GET=0, METHOD_HEAD=1, METHOD_POST=2, METHOD_PUT=3, METHOD_DELETE=4, METHOD_OPTIONS=5, METHOD_TRACE=6, METHOD_CONNECT=7, METHOD_PATCH=8, METHOD_MAX=9
- `Status`: STATUS_DISCONNECTED=0, STATUS_RESOLVING=1, STATUS_CANT_RESOLVE=2, STATUS_CONNECTING=3, STATUS_CANT_CONNECT=4, STATUS_CONNECTED=5, STATUS_REQUESTING=6, STATUS_BODY=7, STATUS_CONNECTION_ERROR=8, STATUS_TLS_HANDSHAKE_ERROR=9
- `ResponseCode`: RESPONSE_CONTINUE=100, RESPONSE_SWITCHING_PROTOCOLS=101, RESPONSE_PROCESSING=102, RESPONSE_OK=200, RESPONSE_CREATED=201, RESPONSE_ACCEPTED=202, RESPONSE_NON_AUTHORITATIVE_INFORMATION=203, RESPONSE_NO_CONTENT=204, RESPONSE_RESET_CONTENT=205, RESPONSE_PARTIAL_CONTENT=206, RESPONSE_MULTI_STATUS=207, RESPONSE_ALREADY_REPORTED=208, RESPONSE_IM_USED=226, RESPONSE_MULTIPLE_CHOICES=300, RESPONSE_MOVED_PERMANENTLY=301, RESPONSE_FOUND=302, RESPONSE_SEE_OTHER=303, RESPONSE_NOT_MODIFIED=304, RESPONSE_USE_PROXY=305, RESPONSE_SWITCH_PROXY=306, RESPONSE_TEMPORARY_REDIRECT=307, RESPONSE_PERMANENT_REDIRECT=308, RESPONSE_BAD_REQUEST=400, RESPONSE_UNAUTHORIZED=401, RESPONSE_PAYMENT_REQUIRED=402, RESPONSE_FORBIDDEN=403, RESPONSE_NOT_FOUND=404, RESPONSE_METHOD_NOT_ALLOWED=405, RESPONSE_NOT_ACCEPTABLE=406, RESPONSE_PROXY_AUTHENTICATION_REQUIRED=407, RESPONSE_REQUEST_TIMEOUT=408, RESPONSE_CONFLICT=409, RESPONSE_GONE=410, RESPONSE_LENGTH_REQUIRED=411, RESPONSE_PRECONDITION_FAILED=412, RESPONSE_REQUEST_ENTITY_TOO_LARGE=413, RESPONSE_REQUEST_URI_TOO_LONG=414, RESPONSE_UNSUPPORTED_MEDIA_TYPE=415, RESPONSE_REQUESTED_RANGE_NOT_SATISFIABLE=416, RESPONSE_EXPECTATION_FAILED=417, RESPONSE_IM_A_TEAPOT=418, RESPONSE_MISDIRECTED_REQUEST=421, RESPONSE_UNPROCESSABLE_ENTITY=422, RESPONSE_LOCKED=423, RESPONSE_FAILED_DEPENDENCY=424, RESPONSE_UPGRADE_REQUIRED=426, RESPONSE_PRECONDITION_REQUIRED=428, RESPONSE_TOO_MANY_REQUESTS=429, RESPONSE_REQUEST_HEADER_FIELDS_TOO_LARGE=431, RESPONSE_UNAVAILABLE_FOR_LEGAL_REASONS=451, RESPONSE_INTERNAL_SERVER_ERROR=500, RESPONSE_NOT_IMPLEMENTED=501, RESPONSE_BAD_GATEWAY=502, RESPONSE_SERVICE_UNAVAILABLE=503, RESPONSE_GATEWAY_TIMEOUT=504, RESPONSE_HTTP_VERSION_NOT_SUPPORTED=505, RESPONSE_VARIANT_ALSO_NEGOTIATES=506, RESPONSE_INSUFFICIENT_STORAGE=507, RESPONSE_LOOP_DETECTED=508, RESPONSE_NOT_EXTENDED=510, RESPONSE_NETWORK_AUTH_REQUIRED=511

## `HashingContext` : `RefCounted` `[instantiable]`

**Enums:**
- `HashType`: HASH_MD5=0, HASH_SHA1=1, HASH_SHA256=2

## `ImageFormatLoader` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `LoaderFlags`: FLAG_NONE=0, FLAG_FORCE_LINEAR=1, FLAG_CONVERT_COLORS=2

## `ImageFormatLoaderExtension` : `ImageFormatLoader` `[instantiable]`

## `ImporterMesh` : `Resource` `[instantiable]`

## `InputEvent` : `Resource` `[abstract/singleton]`

**Properties:**
- `device`: `int`

## `InputEventAction` : `InputEvent` `[instantiable]`

**Properties:**
- `action`: `StringName` = `&""`
- `pressed`: `bool` = `false`
- `strength`: `float` = `1.0`
- `event_index`: `int` = `-1`

## `InputEventFromWindow` : `InputEvent` `[abstract/singleton]`

**Properties:**
- `window_id`: `int`

## `InputEventGesture` : `InputEventWithModifiers` `[abstract/singleton]`

**Properties:**
- `position`: `Vector2`

## `InputEventJoypadButton` : `InputEvent` `[instantiable]`

**Properties:**
- `button_index`: `int` = `0`
- `pressure`: `float` = `0.0`
- `pressed`: `bool` = `false`

## `InputEventJoypadMotion` : `InputEvent` `[instantiable]`

**Properties:**
- `axis`: `int` = `0`
- `axis_value`: `float` = `0.0`

## `InputEventKey` : `InputEventWithModifiers` `[instantiable]`

**Properties:**
- `pressed`: `bool` = `false`
- `keycode`: `int` = `0`
- `physical_keycode`: `int` = `0`
- `key_label`: `int` = `0`
- `unicode`: `int` = `0`
- `location`: `int enum(Unspecified,Left,Right)` = `0`
- `echo`: `bool` = `false`

## `InputEventMIDI` : `InputEvent` `[instantiable]`

**Properties:**
- `channel`: `int` = `0`
- `message`: `int` = `0`
- `pitch`: `int` = `0`
- `velocity`: `int` = `0`
- `instrument`: `int` = `0`
- `pressure`: `int` = `0`
- `controller_number`: `int` = `0`
- `controller_value`: `int` = `0`

## `InputEventMagnifyGesture` : `InputEventGesture` `[instantiable]`

**Properties:**
- `factor`: `float` = `1.0`

## `InputEventMouse` : `InputEventWithModifiers` `[abstract/singleton]`

**Properties:**
- `button_mask`: `int`
- `position`: `Vector2`
- `global_position`: `Vector2`

## `InputEventMouseButton` : `InputEventMouse` `[instantiable]`

**Properties:**
- `factor`: `float` = `1.0`
- `button_index`: `int` = `0`
- `canceled`: `bool` = `false`
- `pressed`: `bool` = `false`
- `double_click`: `bool` = `false`

## `InputEventMouseMotion` : `InputEventMouse` `[instantiable]`

**Properties:**
- `tilt`: `Vector2` = `Vector2(0, 0)`
- `pressure`: `float` = `0.0`
- `pen_inverted`: `bool` = `false`
- `relative`: `Vector2` = `Vector2(0, 0)`
- `screen_relative`: `Vector2` = `Vector2(0, 0)`
- `velocity`: `Vector2` = `Vector2(0, 0)`
- `screen_velocity`: `Vector2` = `Vector2(0, 0)`

## `InputEventPanGesture` : `InputEventGesture` `[instantiable]`

**Properties:**
- `delta`: `Vector2` = `Vector2(0, 0)`

## `InputEventScreenDrag` : `InputEventFromWindow` `[instantiable]`

**Properties:**
- `index`: `int` = `0`
- `tilt`: `Vector2` = `Vector2(0, 0)`
- `pressure`: `float` = `0.0`
- `pen_inverted`: `bool` = `false`
- `position`: `Vector2` = `Vector2(0, 0)`
- `relative`: `Vector2` = `Vector2(0, 0)`
- `screen_relative`: `Vector2` = `Vector2(0, 0)`
- `velocity`: `Vector2` = `Vector2(0, 0)`
- `screen_velocity`: `Vector2` = `Vector2(0, 0)`

## `InputEventScreenTouch` : `InputEventFromWindow` `[instantiable]`

**Properties:**
- `index`: `int` = `0`
- `position`: `Vector2` = `Vector2(0, 0)`
- `canceled`: `bool` = `false`
- `pressed`: `bool` = `false`
- `double_tap`: `bool` = `false`
- `long_press`: `bool` = `false`

## `InputEventShortcut` : `InputEvent` `[instantiable]`

**Properties:**
- `shortcut`: `Shortcut`

## `InputEventWithModifiers` : `InputEventFromWindow` `[abstract/singleton]`

**Properties:**
- `command_or_control_autoremap`: `bool`
- `alt_pressed`: `bool`
- `shift_pressed`: `bool`
- `ctrl_pressed`: `bool`
- `meta_pressed`: `bool`

## `JNISingleton` : `Object` `[instantiable]`

## `JSON` : `Resource` `[instantiable]`

**Properties:**
- `data`: `Nil`

## `JSONRPC` : `Object` `[instantiable]`

**Enums:**
- `ErrorCode`: PARSE_ERROR=-32700, INVALID_REQUEST=-32600, METHOD_NOT_FOUND=-32601, INVALID_PARAMS=-32602, INTERNAL_ERROR=-32603

## `JavaClass` : `RefCounted` `[instantiable]`

## `JavaObject` : `RefCounted` `[instantiable]`

## `JavaScriptObject` : `RefCounted` `[abstract/singleton]`

## `JointLimitation3D` : `Resource` `[instantiable]`

## `JointLimitationCone3D` : `JointLimitation3D` `[instantiable]`

**Properties:**
- `angle`: `float` = `1.5707964`

## `LabelSettings` : `Resource` `[instantiable]`

**Properties:**
- `line_spacing`: `float` = `3.0`
- `paragraph_spacing`: `float` = `0.0`
- `font`: `Font`
- `font_size`: `int` = `16`
- `font_color`: `Color` = `Color(1, 1, 1, 1)`
- `outline_size`: `int` = `0`
- `outline_color`: `Color` = `Color(1, 1, 1, 1)`
- `shadow_size`: `int` = `1`
- `shadow_color`: `Color` = `Color(0, 0, 0, 0)`
- `shadow_offset`: `Vector2` = `Vector2(1, 1)`
- `stacked_outline_count`: `int` = `0`
- `stacked_shadow_count`: `int` = `0`

## `Logger` : `RefCounted` `[instantiable]`

**Enums:**
- `ErrorType`: ERROR_TYPE_ERROR=0, ERROR_TYPE_WARNING=1, ERROR_TYPE_SCRIPT=2, ERROR_TYPE_SHADER=3

## `MainLoop` : `Object` `[instantiable]`

**Signals:** `on_request_permissions_result(permission: String, granted: bool)`

## `MeshConvexDecompositionSettings` : `RefCounted` `[instantiable]`

**Properties:**
- `max_concavity`: `float` = `1.0`
- `symmetry_planes_clipping_bias`: `float` = `0.05`
- `revolution_axes_clipping_bias`: `float` = `0.05`
- `min_volume_per_convex_hull`: `float` = `0.0001`
- `resolution`: `int` = `10000`
- `max_num_vertices_per_convex_hull`: `int` = `32`
- `plane_downsampling`: `int` = `4`
- `convex_hull_downsampling`: `int` = `4`
- `normalize_mesh`: `bool` = `false`
- `mode`: `int enum(Voxel,Tetrahedron)` = `0`
- `convex_hull_approximation`: `bool` = `true`
- `max_convex_hulls`: `int` = `1`
- `project_hull_vertices`: `bool` = `true`

**Enums:**
- `Mode`: CONVEX_DECOMPOSITION_MODE_VOXEL=0, CONVEX_DECOMPOSITION_MODE_TETRAHEDRON=1

## `MissingResource` : `Resource` `[instantiable]`

## `MobileVRInterface` : `XRInterface` `[instantiable]`

**Properties:**
- `eye_height`: `float` = `1.85`
- `iod`: `float` = `6.0`
- `display_width`: `float` = `14.5`
- `display_to_lens`: `float` = `4.0`
- `offset_rect`: `Rect2` = `Rect2(0, 0, 1, 1)`
- `oversample`: `float` = `1.5`
- `k1`: `float` = `0.215`
- `k2`: `float` = `0.215`
- `vrs_min_radius`: `float` = `20.0`
- `vrs_strength`: `float` = `1.0`

## `MovieWriter` : `Object` `[instantiable]`

## `MultiplayerAPI` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `RPCMode`: RPC_MODE_DISABLED=0, RPC_MODE_ANY_PEER=1, RPC_MODE_AUTHORITY=2

**Signals:** `peer_connected(id: int)`, `peer_disconnected(id: int)`, `connected_to_server()`, `connection_failed()`, `server_disconnected()`

## `MultiplayerAPIExtension` : `MultiplayerAPI` `[instantiable]`

## `MultiplayerPeer` : `PacketPeer` `[abstract/singleton]`

**Properties:**
- `refuse_new_connections`: `bool`
- `transfer_mode`: `int enum(Unreliable,Unreliable Ordered,Reliable)`
- `transfer_channel`: `int`

**Enums:**
- `ConnectionStatus`: CONNECTION_DISCONNECTED=0, CONNECTION_CONNECTING=1, CONNECTION_CONNECTED=2
- `TransferMode`: TRANSFER_MODE_UNRELIABLE=0, TRANSFER_MODE_UNRELIABLE_ORDERED=1, TRANSFER_MODE_RELIABLE=2

**Signals:** `peer_connected(id: int)`, `peer_disconnected(id: int)`

## `MultiplayerPeerExtension` : `MultiplayerPeer` `[instantiable]`

## `Mutex` : `RefCounted` `[instantiable]`

## `Node3DGizmo` : `RefCounted` `[abstract/singleton]`

## `Noise` : `Resource` `[abstract/singleton]`

## `Object` `[instantiable]`

**Enums:**
- `ConnectFlags`: CONNECT_DEFERRED=1, CONNECT_PERSIST=2, CONNECT_ONE_SHOT=4, CONNECT_REFERENCE_COUNTED=8, CONNECT_APPEND_SOURCE_OBJECT=16

**Signals:** `script_changed()`, `property_list_changed()`

## `OfflineMultiplayerPeer` : `MultiplayerPeer` `[instantiable]`

## `OggPacketSequence` : `Resource` `[instantiable]`

**Properties:**
- `packet_data`: `Array` = `[]`
- `granule_positions`: `PackedInt64Array` = `PackedInt64Array()`
- `sampling_rate`: `float` = `0.0`

## `OggPacketSequencePlayback` : `RefCounted` `[instantiable]`

## `OpenXRAPIExtension` : `RefCounted` `[instantiable]`

**Enums:**
- `OpenXRAlphaBlendModeSupport`: OPENXR_ALPHA_BLEND_MODE_SUPPORT_NONE=0, OPENXR_ALPHA_BLEND_MODE_SUPPORT_REAL=1, OPENXR_ALPHA_BLEND_MODE_SUPPORT_EMULATING=2

## `OpenXRAction` : `Resource` `[instantiable]`

**Properties:**
- `localized_name`: `String`
- `action_type`: `int enum(bool,float,vector2,pose)`
- `toplevel_paths`: `PackedStringArray`

**Enums:**
- `ActionType`: OPENXR_ACTION_BOOL=0, OPENXR_ACTION_FLOAT=1, OPENXR_ACTION_VECTOR2=2, OPENXR_ACTION_POSE=3

## `OpenXRActionBindingModifier` : `OpenXRBindingModifier` `[instantiable]`

## `OpenXRActionMap` : `Resource` `[instantiable]`

**Properties:**
- `action_sets`: `Array`
- `interaction_profiles`: `Array`

## `OpenXRActionSet` : `Resource` `[instantiable]`

**Properties:**
- `localized_name`: `String`
- `priority`: `int`
- `actions`: `Array`

## `OpenXRAnalogThresholdModifier` : `OpenXRActionBindingModifier` `[instantiable]`

**Properties:**
- `on_threshold`: `float`
- `off_threshold`: `float`
- `on_haptic`: `OpenXRHapticBase`
- `off_haptic`: `OpenXRHapticBase`

## `OpenXRAnchorTracker` : `OpenXRSpatialEntityTracker` `[instantiable]`

**Properties:**
- `uuid`: `String`

**Signals:** `uuid_changed()`

## `OpenXRAndroidThreadSettingsExtension` : `OpenXRExtensionWrapper` `[instantiable]`

**Enums:**
- `ThreadType`: THREAD_TYPE_APPLICATION_MAIN=0, THREAD_TYPE_APPLICATION_WORKER=1, THREAD_TYPE_RENDERER_MAIN=2, THREAD_TYPE_RENDERER_WORKER=3

## `OpenXRBindingModifier` : `Resource` `[abstract/singleton]`

## `OpenXRDpadBindingModifier` : `OpenXRIPBindingModifier` `[instantiable]`

**Properties:**
- `action_set`: `OpenXRActionSet`
- `input_path`: `String`
- `threshold`: `float`
- `threshold_released`: `float`
- `center_region`: `float`
- `wedge_angle`: `float`
- `is_sticky`: `bool`
- `on_haptic`: `OpenXRHapticBase`
- `off_haptic`: `OpenXRHapticBase`

## `OpenXRExtensionWrapper` : `Object` `[instantiable]`

## `OpenXRExtensionWrapperExtension` : `OpenXRExtensionWrapper` `[instantiable]`

## `OpenXRFrameSynthesisExtension` : `OpenXRExtensionWrapper` `[instantiable]`

**Properties:**
- `enabled`: `bool`
- `relax_frame_interval`: `bool`

## `OpenXRFutureExtension` : `OpenXRExtensionWrapper` `[instantiable]`

## `OpenXRFutureResult` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `ResultStatus`: RESULT_RUNNING=0, RESULT_FINISHED=1, RESULT_CANCELLED=2

**Signals:** `completed(result: OpenXRFutureResult)`

## `OpenXRHapticBase` : `Resource` `[abstract/singleton]`

## `OpenXRHapticVibration` : `OpenXRHapticBase` `[instantiable]`

**Properties:**
- `duration`: `int`
- `frequency`: `float`
- `amplitude`: `float`

## `OpenXRIPBinding` : `Resource` `[instantiable]`

**Properties:**
- `action`: `OpenXRAction`
- `binding_path`: `String`
- `binding_modifiers`: `Array`

## `OpenXRIPBindingModifier` : `OpenXRBindingModifier` `[instantiable]`

## `OpenXRInteractionProfile` : `Resource` `[instantiable]`

**Properties:**
- `interaction_profile_path`: `String`
- `bindings`: `Array`
- `binding_modifiers`: `Array`

## `OpenXRInteractionProfileMetadata` : `Object` `[instantiable]`

## `OpenXRInterface` : `XRInterface` `[instantiable]`

**Properties:**
- `display_refresh_rate`: `float`
- `render_target_size_multiplier`: `float`
- `foveation_level`: `int`
- `foveation_dynamic`: `bool`
- `foveation_with_subsampled_images`: `bool`
- `vrs_min_radius`: `float`
- `vrs_strength`: `float`

**Enums:**
- `SessionState`: SESSION_STATE_UNKNOWN=0, SESSION_STATE_IDLE=1, SESSION_STATE_READY=2, SESSION_STATE_SYNCHRONIZED=3, SESSION_STATE_VISIBLE=4, SESSION_STATE_FOCUSED=5, SESSION_STATE_STOPPING=6, SESSION_STATE_LOSS_PENDING=7, SESSION_STATE_EXITING=8
- `ViewConfiguration`: VIEW_CONFIGURATION_MONO=0, VIEW_CONFIGURATION_STEREO=1, VIEW_CONFIGURATION_STEREO_WITH_INSET=2, VIEW_CONFIGURATION_UNSET=254, VIEW_CONFIGURATION_UNKNOWN=255
- `Hand`: HAND_LEFT=0, HAND_RIGHT=1, HAND_MAX=2
- `HandMotionRange`: HAND_MOTION_RANGE_UNOBSTRUCTED=0, HAND_MOTION_RANGE_CONFORM_TO_CONTROLLER=1, HAND_MOTION_RANGE_MAX=2
- `HandTrackedSource`: HAND_TRACKED_SOURCE_UNKNOWN=0, HAND_TRACKED_SOURCE_UNOBSTRUCTED=1, HAND_TRACKED_SOURCE_CONTROLLER=2, HAND_TRACKED_SOURCE_MAX=3
- `HandJoints`: HAND_JOINT_PALM=0, HAND_JOINT_WRIST=1, HAND_JOINT_THUMB_METACARPAL=2, HAND_JOINT_THUMB_PROXIMAL=3, HAND_JOINT_THUMB_DISTAL=4, HAND_JOINT_THUMB_TIP=5, HAND_JOINT_INDEX_METACARPAL=6, HAND_JOINT_INDEX_PROXIMAL=7, HAND_JOINT_INDEX_INTERMEDIATE=8, HAND_JOINT_INDEX_DISTAL=9, HAND_JOINT_INDEX_TIP=10, HAND_JOINT_MIDDLE_METACARPAL=11, HAND_JOINT_MIDDLE_PROXIMAL=12, HAND_JOINT_MIDDLE_INTERMEDIATE=13, HAND_JOINT_MIDDLE_DISTAL=14, HAND_JOINT_MIDDLE_TIP=15, HAND_JOINT_RING_METACARPAL=16, HAND_JOINT_RING_PROXIMAL=17, HAND_JOINT_RING_INTERMEDIATE=18, HAND_JOINT_RING_DISTAL=19, HAND_JOINT_RING_TIP=20, HAND_JOINT_LITTLE_METACARPAL=21, HAND_JOINT_LITTLE_PROXIMAL=22, HAND_JOINT_LITTLE_INTERMEDIATE=23, HAND_JOINT_LITTLE_DISTAL=24, HAND_JOINT_LITTLE_TIP=25, HAND_JOINT_MAX=26
- `PerfSettingsLevel`: PERF_SETTINGS_LEVEL_POWER_SAVINGS=0, PERF_SETTINGS_LEVEL_SUSTAINED_LOW=1, PERF_SETTINGS_LEVEL_SUSTAINED_HIGH=2, PERF_SETTINGS_LEVEL_BOOST=3
- `PerfSettingsSubDomain`: PERF_SETTINGS_SUB_DOMAIN_COMPOSITING=0, PERF_SETTINGS_SUB_DOMAIN_RENDERING=1, PERF_SETTINGS_SUB_DOMAIN_THERMAL=2
- `PerfSettingsNotificationLevel`: PERF_SETTINGS_NOTIF_LEVEL_NORMAL=0, PERF_SETTINGS_NOTIF_LEVEL_WARNING=1, PERF_SETTINGS_NOTIF_LEVEL_IMPAIRED=2
- `HandJointFlags`: HAND_JOINT_NONE=0, HAND_JOINT_ORIENTATION_VALID=1, HAND_JOINT_ORIENTATION_TRACKED=2, HAND_JOINT_POSITION_VALID=4, HAND_JOINT_POSITION_TRACKED=8, HAND_JOINT_LINEAR_VELOCITY_VALID=16, HAND_JOINT_ANGULAR_VELOCITY_VALID=32

**Signals:** `session_begun()`, `session_stopping()`, `session_synchronized()`, `session_focussed()`, `session_visible()`, `session_loss_pending()`, `instance_exiting()`, `pose_recentered()`, `refresh_rate_changed(refresh_rate: float)`, `cpu_level_changed(sub_domain: int, from_level: int, to_level: int)`, `gpu_level_changed(sub_domain: int, from_level: int, to_level: int)`, `user_presence_changed(is_user_present: bool)`

## `OpenXRMarkerTracker` : `OpenXRSpatialEntityTracker` `[instantiable]`

**Properties:**
- `bounds_size`: `int`
- `marker_type`: `int`
- `marker_id`: `int`

## `OpenXRPlaneTracker` : `OpenXRSpatialEntityTracker` `[instantiable]`

**Properties:**
- `bounds_size`: `int`
- `plane_alignment`: `int`
- `plane_label`: `String`

**Signals:** `mesh_changed()`

## `OpenXRRenderModelExtension` : `OpenXRExtensionWrapper` `[instantiable]`

**Signals:** `render_model_added(render_model: RID)`, `render_model_removed(render_model: RID)`, `render_model_top_level_path_changed(render_model: RID)`

## `OpenXRSpatialAnchorCapability` : `OpenXRExtensionWrapper` `[instantiable]`

**Enums:**
- `PersistenceScope`: PERSISTENCE_SCOPE_SYSTEM_MANAGED=1, PERSISTENCE_SCOPE_LOCAL_ANCHORS=1000781000

## `OpenXRSpatialCapabilityConfigurationAnchor` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

## `OpenXRSpatialCapabilityConfigurationAprilTag` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

**Properties:**
- `april_dict`: `int`

**Enums:**
- `AprilTagDict`: APRIL_TAG_DICT_16H5=1, APRIL_TAG_DICT_25H9=2, APRIL_TAG_DICT_36H10=3, APRIL_TAG_DICT_36H11=4

## `OpenXRSpatialCapabilityConfigurationAruco` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

**Properties:**
- `aruco_dict`: `int`

**Enums:**
- `ArucoDict`: ARUCO_DICT_4X4_50=1, ARUCO_DICT_4X4_100=2, ARUCO_DICT_4X4_250=3, ARUCO_DICT_4X4_1000=4, ARUCO_DICT_5X5_50=5, ARUCO_DICT_5X5_100=6, ARUCO_DICT_5X5_250=7, ARUCO_DICT_5X5_1000=8, ARUCO_DICT_6X6_50=9, ARUCO_DICT_6X6_100=10, ARUCO_DICT_6X6_250=11, ARUCO_DICT_6X6_1000=12, ARUCO_DICT_7X7_50=13, ARUCO_DICT_7X7_100=14, ARUCO_DICT_7X7_250=15, ARUCO_DICT_7X7_1000=16

## `OpenXRSpatialCapabilityConfigurationBaseHeader` : `RefCounted` `[instantiable]`

## `OpenXRSpatialCapabilityConfigurationMicroQrCode` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

## `OpenXRSpatialCapabilityConfigurationPlaneTracking` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

## `OpenXRSpatialCapabilityConfigurationQrCode` : `OpenXRSpatialCapabilityConfigurationBaseHeader` `[instantiable]`

## `OpenXRSpatialComponentAnchorList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentBounded2DList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentBounded3DList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentData` : `RefCounted` `[instantiable]`

## `OpenXRSpatialComponentMarkerList` : `OpenXRSpatialComponentData` `[instantiable]`

**Enums:**
- `MarkerType`: MARKER_TYPE_UNKNOWN=0, MARKER_TYPE_QRCODE=1, MARKER_TYPE_MICRO_QRCODE=2, MARKER_TYPE_ARUCO=3, MARKER_TYPE_APRIL_TAG=4, MARKER_TYPE_MAX=5

## `OpenXRSpatialComponentMesh2DList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentMesh3DList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentParentList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentPersistenceList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialComponentPlaneAlignmentList` : `OpenXRSpatialComponentData` `[instantiable]`

**Enums:**
- `PlaneAlignment`: PLANE_ALIGNMENT_HORIZONTAL_UPWARD=0, PLANE_ALIGNMENT_HORIZONTAL_DOWNWARD=1, PLANE_ALIGNMENT_VERTICAL=2, PLANE_ALIGNMENT_ARBITRARY=3

## `OpenXRSpatialComponentPlaneSemanticLabelList` : `OpenXRSpatialComponentData` `[instantiable]`

**Enums:**
- `PlaneSemanticLabel`: PLANE_SEMANTIC_LABEL_UNCATEGORIZED=1, PLANE_SEMANTIC_LABEL_FLOOR=2, PLANE_SEMANTIC_LABEL_WALL=3, PLANE_SEMANTIC_LABEL_CEILING=4, PLANE_SEMANTIC_LABEL_TABLE=5

## `OpenXRSpatialComponentPolygon2DList` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRSpatialContainerExtension` : `OpenXRExtensionWrapper` `[instantiable]`

**Signals:** `spatial_container_bounds_changed(spatial_container_rid: RID, spatial_container_infinite_bounds: bool, spatial_container_bounds_mode: int, spatial_container_bounds: Vector3)`, `spatial_container_bounds_mode_request_denied(spatial_container_rid: RID)`, `spatial_container_closed(spatial_container_rid: RID)`, `spatial_container_interactable_changed(spatial_container_rid: RID, spatial_container_interactable: bool)`, `spatial_container_visible_changed(spatial_container_rid: RID, spatial_container_visible: bool)`, `spatial_container_visible_request_denied(spatial_container_rid: RID)`

## `OpenXRSpatialContainerSelfRenderingExtension` : `OpenXRExtensionWrapper` `[instantiable]`

## `OpenXRSpatialContainerState` : `RefCounted` `[instantiable]`

**Enums:**
- `BoundsMode`: BOUNDS_MODE_BOUNDED=0, BOUNDS_MODE_IMMERSIVE=1

## `OpenXRSpatialContextPersistenceConfig` : `OpenXRStructureBase` `[instantiable]`

## `OpenXRSpatialEntityExtension` : `OpenXRExtensionWrapper` `[instantiable]`

**Enums:**
- `Capability`: CAPABILITY_PLANE_TRACKING=1000741000, CAPABILITY_MARKER_TRACKING_QR_CODE=1000743000, CAPABILITY_MARKER_TRACKING_MICRO_QR_CODE=1000743001, CAPABILITY_MARKER_TRACKING_ARUCO_MARKER=1000743002, CAPABILITY_MARKER_TRACKING_APRIL_TAG=1000743003, CAPABILITY_ANCHOR=1000762000
- `ComponentType`: COMPONENT_TYPE_BOUNDED_2D=1, COMPONENT_TYPE_BOUNDED_3D=2, COMPONENT_TYPE_PARENT=3, COMPONENT_TYPE_MESH_3D=4, COMPONENT_TYPE_PLANE_ALIGNMENT=1000741000, COMPONENT_TYPE_MESH_2D=1000741001, COMPONENT_TYPE_POLYGON_2D=1000741002, COMPONENT_TYPE_PLANE_SEMANTIC_LABEL=1000741003, COMPONENT_TYPE_MARKER=1000743000, COMPONENT_TYPE_ANCHOR=1000762000, COMPONENT_TYPE_PERSISTENCE=1000763000
- `TrackingState`: TRACKING_UNSUPPORTED_CAPABILITY=-3, TRACKING_NO_PERMISSION=-2, TRACKING_SETUP_FAILED=-1, TRACKING_NOT_ACTIVE=0, TRACKING_SETTING_UP=1, TRACKING_ENABLED=2

**Signals:** `spatial_discovery_recommended(spatial_context: RID)`

## `OpenXRSpatialEntityTracker` : `XRPositionalTracker` `[instantiable]`

**Properties:**
- `entity`: `RID`
- `spatial_tracking_state`: `int`

**Enums:**
- `EntityTrackingState`: ENTITY_TRACKING_STATE_STOPPED=1, ENTITY_TRACKING_STATE_PAUSED=2, ENTITY_TRACKING_STATE_TRACKING=3

**Signals:** `next_changed()`, `spatial_tracking_state_changed(spatial_tracking_state: int)`

## `OpenXRSpatialMarkerTrackingCapability` : `OpenXRExtensionWrapper` `[instantiable]`

**Enums:**
- `MarkerTypeFlags`: MARKER_QR_CODE=1, MARKER_MICRO_QR_CODE=2, MARKER_ARUCO=4, MARKER_APRIL_TAG=8

## `OpenXRSpatialPlaneTrackingCapability` : `OpenXRExtensionWrapper` `[instantiable]`

## `OpenXRSpatialQueryResultData` : `OpenXRSpatialComponentData` `[instantiable]`

## `OpenXRStructureBase` : `RefCounted` `[instantiable]`

**Properties:**
- `next`: `OpenXRStructureBase`

## `OptimizedTranslation` : `Translation` `[instantiable]`

## `PCKPacker` : `RefCounted` `[instantiable]`

## `PackedDataContainer` : `Resource` `[instantiable]`

## `PackedDataContainerRef` : `RefCounted` `[abstract/singleton]`

## `PackedScene` : `Resource` `[instantiable]`

**Enums:**
- `GenEditState`: GEN_EDIT_STATE_DISABLED=0, GEN_EDIT_STATE_INSTANCE=1, GEN_EDIT_STATE_MAIN=2, GEN_EDIT_STATE_MAIN_INHERITED=3

## `PacketPeer` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `encode_buffer_max_size`: `int`

## `PacketPeerDTLS` : `PacketPeer` `[instantiable]`

**Enums:**
- `Status`: STATUS_DISCONNECTED=0, STATUS_HANDSHAKING=1, STATUS_CONNECTED=2, STATUS_ERROR=3, STATUS_ERROR_HOSTNAME_MISMATCH=4

## `PacketPeerExtension` : `PacketPeer` `[instantiable]`

## `PacketPeerStream` : `PacketPeer` `[instantiable]`

**Properties:**
- `input_buffer_max_size`: `int` = `65532`
- `output_buffer_max_size`: `int` = `65532`

## `PacketPeerUDP` : `PacketPeer` `[instantiable]`

## `PhysicsCastMotionResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `safe_fraction`: `float` = `1.0`
- `unsafe_fraction`: `float` = `1.0`

## `PhysicsCastMotionResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `safe_fraction`: `float` = `1.0`
- `unsafe_fraction`: `float` = `1.0`

## `PhysicsCollideShapeResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_collisions`: `int` = `32`

## `PhysicsCollideShapeResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_collisions`: `int` = `32`

## `PhysicsGetRestInfoResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `point`: `Vector2` = `Vector2(0, 0)`
- `normal`: `Vector2` = `Vector2(0, 0)`
- `collider_rid`: `RID` = `RID()`
- `collider_id`: `int` = `0`
- `collider_shape`: `int` = `0`
- `collider_velocity`: `Vector2` = `Vector2(0, 0)`

## `PhysicsGetRestInfoResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `point`: `Vector3` = `Vector3(0, 0, 0)`
- `normal`: `Vector3` = `Vector3(0, 0, 0)`
- `collider_rid`: `RID` = `RID()`
- `collider_id`: `int` = `0`
- `collider_shape`: `int` = `0`
- `collider_velocity`: `Vector3` = `Vector3(0, 0, 0)`

## `PhysicsIntersectPointResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_intersections`: `int` = `32`

## `PhysicsIntersectPointResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_intersections`: `int` = `32`

## `PhysicsIntersectRayResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `position`: `Vector2` = `Vector2(0, 0)`
- `normal`: `Vector2` = `Vector2(0, 0)`
- `collider_rid`: `RID` = `RID()`
- `collider_id`: `int` = `0`
- `collider`: `Object`
- `collider_shape`: `int` = `0`

## `PhysicsIntersectRayResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `position`: `Vector3` = `Vector3(0, 0, 0)`
- `normal`: `Vector3` = `Vector3(0, 0, 0)`
- `collider_rid`: `RID` = `RID()`
- `collider_id`: `int` = `0`
- `collider`: `Object`
- `collider_shape`: `int` = `0`
- `collider_face_index`: `int` = `-1`

## `PhysicsIntersectShapeResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_intersections`: `int` = `32`

## `PhysicsIntersectShapeResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `max_intersections`: `int` = `32`

## `PolygonPathFinder` : `Resource` `[instantiable]`

## `RandomNumberGenerator` : `RefCounted` `[instantiable]`

**Properties:**
- `seed`: `int` = `0`
- `state`: `int` = `0`

## `RefCounted` : `Object` `[instantiable]`

## `RegEx` : `RefCounted` `[instantiable]`

## `RegExMatch` : `RefCounted` `[instantiable]`

**Properties:**
- `subject`: `String` = `""`
- `names`: `Dictionary` = `{}`
- `strings`: `Array` = `PackedStringArray()`

## `RenderData` : `Object` `[abstract/singleton]`

## `RenderDataExtension` : `RenderData` `[instantiable]`

## `RenderDataRD` : `RenderData` `[instantiable]`

## `RenderSceneBuffers` : `RefCounted` `[abstract/singleton]`

## `RenderSceneBuffersConfiguration` : `RefCounted` `[instantiable]`

**Properties:**
- `render_target`: `RID` = `RID()`
- `internal_size`: `Vector2i` = `Vector2i(0, 0)`
- `target_size`: `Vector2i` = `Vector2i(0, 0)`
- `view_count`: `int` = `1`
- `scaling_3d_mode`: `int enum(Nearest (Fastest):5,Bilinear (Fastest):0,FSR 1.0 (Fast):1,FSR 2.2 (Slow):2,MetalFX (Spatial - Fast):3,MetalFX (Temporal - Slow):4)` = `255`
- `msaa_3d`: `int enum(Disabled,2x,4x,8x)` = `0`
- `screen_space_aa`: `int enum(Disabled,FXAA,SMAA)` = `0`
- `fsr_sharpness`: `bool` = `0.0`
- `texture_mipmap_bias`: `bool` = `0.0`
- `anisotropic_filtering_level`: `int` = `2`

## `RenderSceneBuffersExtension` : `RenderSceneBuffers` `[instantiable]`

## `RenderSceneBuffersRD` : `RenderSceneBuffers` `[instantiable]`

## `RenderSceneData` : `Object` `[abstract/singleton]`

## `RenderSceneDataExtension` : `RenderSceneData` `[instantiable]`

## `RenderSceneDataRD` : `RenderSceneData` `[instantiable]`

## `Resource` : `RefCounted` `[instantiable]`

**Properties:**
- `resource_local_to_scene`: `bool` = `false`
- `resource_path`: `String` = `""`
- `resource_name`: `String` = `""`

**Enums:**
- `DeepDuplicateMode`: DEEP_DUPLICATE_NONE=0, DEEP_DUPLICATE_INTERNAL=1, DEEP_DUPLICATE_ALL=2

**Signals:** `changed()`, `setup_local_to_scene_requested()`

## `ResourceFormatLoader` : `RefCounted` `[instantiable]`

**Enums:**
- `CacheMode`: CACHE_MODE_IGNORE=0, CACHE_MODE_REUSE=1, CACHE_MODE_REPLACE=2, CACHE_MODE_IGNORE_DEEP=3, CACHE_MODE_REPLACE_DEEP=4

## `ResourceFormatSaver` : `RefCounted` `[instantiable]`

## `ResourceImporter` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `ImportOrder`: IMPORT_ORDER_DEFAULT=0, IMPORT_ORDER_SCENE=100

## `RichTextEffect` : `Resource` `[instantiable]`

## `SceneMultiplayer` : `MultiplayerAPI` `[instantiable]`

**Properties:**
- `root_path`: `NodePath` = `NodePath("")`
- `auth_callback`: `Callable` = `Callable()`
- `auth_timeout`: `float` = `3.0`
- `allow_object_decoding`: `bool` = `false`
- `refuse_new_connections`: `bool` = `false`
- `server_relay`: `bool` = `true`
- `max_sync_packet_size`: `int` = `1350`
- `max_delta_packet_size`: `int` = `65535`

**Signals:** `peer_authenticating(id: int)`, `peer_authentication_failed(id: int)`, `peer_packet(id: int, packet: PackedByteArray)`

## `SceneReplicationConfig` : `Resource` `[instantiable]`

**Enums:**
- `ReplicationMode`: REPLICATION_MODE_NEVER=0, REPLICATION_MODE_ALWAYS=1, REPLICATION_MODE_ON_CHANGE=2

## `SceneState` : `RefCounted` `[abstract/singleton]`

**Enums:**
- `GenEditState`: GEN_EDIT_STATE_DISABLED=0, GEN_EDIT_STATE_INSTANCE=1, GEN_EDIT_STATE_MAIN=2, GEN_EDIT_STATE_MAIN_INHERITED=3

## `SceneTree` : `MainLoop` `[instantiable]`

**Properties:**
- `auto_accept_quit`: `bool` = `true`
- `quit_on_go_back`: `bool` = `true`
- `debug_collisions_hint`: `bool` = `false`
- `debug_paths_hint`: `bool` = `false`
- `debug_navigation_hint`: `bool` = `false`
- `paused`: `bool` = `false`
- `multiplayer_poll`: `bool` = `true`
- `physics_interpolation`: `bool` = `false`

**Enums:**
- `GroupCallFlags`: GROUP_CALL_DEFAULT=0, GROUP_CALL_REVERSE=1, GROUP_CALL_DEFERRED=2, GROUP_CALL_UNIQUE=4

**Signals:** `tree_changed()`, `scene_changed()`, `tree_process_mode_changed()`, `node_added(node: Node)`, `node_removed(node: Node)`, `node_renamed(node: Node)`, `node_configuration_warning_changed(node: Node)`, `process_frame()`, `physics_frame()`

## `SceneTreeTimer` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `time_left`: `float`

**Signals:** `timeout()`

## `Script` : `Resource` `[abstract/singleton]`

## `ScriptBacktrace` : `RefCounted` `[instantiable]`

## `ScriptExtension` : `Script` `[instantiable]`

## `ScriptLanguage` : `Object` `[abstract/singleton]`

**Enums:**
- `ScriptNameCasing`: SCRIPT_NAME_CASING_AUTO=0, SCRIPT_NAME_CASING_PASCAL_CASE=1, SCRIPT_NAME_CASING_SNAKE_CASE=2, SCRIPT_NAME_CASING_KEBAB_CASE=3, SCRIPT_NAME_CASING_CAMEL_CASE=4

## `ScriptLanguageExtension` : `ScriptLanguage` `[instantiable]`

**Enums:**
- `LookupResultType`: LOOKUP_RESULT_SCRIPT_LOCATION=0, LOOKUP_RESULT_CLASS=1, LOOKUP_RESULT_CLASS_CONSTANT=2, LOOKUP_RESULT_CLASS_PROPERTY=3, LOOKUP_RESULT_CLASS_METHOD=4, LOOKUP_RESULT_CLASS_SIGNAL=5, LOOKUP_RESULT_CLASS_ENUM=6, LOOKUP_RESULT_CLASS_TBD_GLOBALSCOPE=7, LOOKUP_RESULT_CLASS_ANNOTATION=8, LOOKUP_RESULT_LOCAL_CONSTANT=9, LOOKUP_RESULT_LOCAL_VARIABLE=10, LOOKUP_RESULT_MAX=11
- `CodeCompletionLocation`: LOCATION_LOCAL=0, LOCATION_PARENT_MASK=256, LOCATION_OTHER_USER_CODE=512, LOCATION_OTHER=1024
- `CodeCompletionKind`: CODE_COMPLETION_KIND_CLASS=0, CODE_COMPLETION_KIND_FUNCTION=1, CODE_COMPLETION_KIND_SIGNAL=2, CODE_COMPLETION_KIND_VARIABLE=3, CODE_COMPLETION_KIND_MEMBER=4, CODE_COMPLETION_KIND_ENUM=5, CODE_COMPLETION_KIND_CONSTANT=6, CODE_COMPLETION_KIND_NODE_PATH=7, CODE_COMPLETION_KIND_FILE_PATH=8, CODE_COMPLETION_KIND_PLAIN_TEXT=9, CODE_COMPLETION_KIND_KEYWORD=10, CODE_COMPLETION_KIND_MAX=11

## `Semaphore` : `RefCounted` `[instantiable]`

## `ShaderInclude` : `Resource` `[instantiable]`

**Properties:**
- `code`: `String` = `""`

## `ShaderIncludeDB` : `Object` `[instantiable]`

## `Shortcut` : `Resource` `[instantiable]`

**Properties:**
- `events`: `Array` = `[]`

## `SkeletonModification2D` : `Resource` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `execution_mode`: `int enum(process,physics_process)` = `0`

## `SkeletonModification2DCCDIK` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `target_nodepath`: `NodePath` = `NodePath("")`
- `tip_nodepath`: `NodePath` = `NodePath("")`
- `ccdik_data_chain_length`: `int` = `0`

## `SkeletonModification2DFABRIK` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `target_nodepath`: `NodePath` = `NodePath("")`
- `fabrik_data_chain_length`: `int` = `0`

## `SkeletonModification2DJiggle` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `target_nodepath`: `NodePath` = `NodePath("")`
- `jiggle_data_chain_length`: `int` = `0`
- `stiffness`: `float` = `3.0`
- `mass`: `float` = `0.75`
- `damping`: `float` = `0.75`
- `use_gravity`: `bool` = `false`
- `gravity`: `Vector2` = `Vector2(0, 6)`

## `SkeletonModification2DLookAt` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `bone_index`: `int` = `-1`
- `bone2d_node`: `NodePath` = `NodePath("")`
- `target_nodepath`: `NodePath` = `NodePath("")`

## `SkeletonModification2DPhysicalBones` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `physical_bone_chain_length`: `int` = `0`

## `SkeletonModification2DStackHolder` : `SkeletonModification2D` `[instantiable]`

## `SkeletonModification2DTwoBoneIK` : `SkeletonModification2D` `[instantiable]`

**Properties:**
- `target_nodepath`: `NodePath` = `NodePath("")`
- `target_minimum_distance`: `float` = `0.0`
- `target_maximum_distance`: `float` = `0.0`
- `flip_bend_direction`: `bool` = `false`

## `SkeletonModificationStack2D` : `Resource` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `false`
- `strength`: `float` = `1.0`
- `modification_count`: `int` = `0`

## `SpriteFrames` : `Resource` `[instantiable]`

**Enums:**
- `LoopMode`: LOOP_NONE=0, LOOP_LINEAR=1, LOOP_PINGPONG=2

## `StreamPeer` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `big_endian`: `bool`

## `StreamPeerBuffer` : `StreamPeer` `[instantiable]`

**Properties:**
- `data_array`: `PackedByteArray` = `PackedByteArray()`

## `StreamPeerExtension` : `StreamPeer` `[instantiable]`

## `StreamPeerGZIP` : `StreamPeer` `[instantiable]`

## `StreamPeerSocket` : `StreamPeer` `[abstract/singleton]`

**Enums:**
- `Status`: STATUS_NONE=0, STATUS_CONNECTING=1, STATUS_CONNECTED=2, STATUS_ERROR=3

## `StreamPeerTCP` : `StreamPeerSocket` `[instantiable]`

## `StreamPeerTLS` : `StreamPeer` `[instantiable]`

**Enums:**
- `Status`: STATUS_DISCONNECTED=0, STATUS_HANDSHAKING=1, STATUS_CONNECTED=2, STATUS_ERROR=3, STATUS_ERROR_HOSTNAME_MISMATCH=4

## `StreamPeerUDS` : `StreamPeerSocket` `[instantiable]`

## `StyleBox` : `Resource` `[instantiable]`

**Properties:**
- `content_margin_left`: `float`
- `content_margin_top`: `float`
- `content_margin_right`: `float`
- `content_margin_bottom`: `float`

## `StyleBoxEmpty` : `StyleBox` `[instantiable]`

## `StyleBoxFlat` : `StyleBox` `[instantiable]`

**Properties:**
- `bg_color`: `Color` = `Color(0.6, 0.6, 0.6, 1)`
- `draw_center`: `bool` = `true`
- `skew`: `Vector2` = `Vector2(0, 0)`
- `border_width_left`: `int` = `0`
- `border_width_top`: `int` = `0`
- `border_width_right`: `int` = `0`
- `border_width_bottom`: `int` = `0`
- `border_color`: `Color` = `Color(0.8, 0.8, 0.8, 1)`
- `border_blend`: `bool` = `false`
- `corner_radius_top_left`: `int` = `0`
- `corner_radius_top_right`: `int` = `0`
- `corner_radius_bottom_right`: `int` = `0`
- `corner_radius_bottom_left`: `int` = `0`
- `corner_detail`: `int` = `8`
- `expand_margin_left`: `float` = `0.0`
- `expand_margin_top`: `float` = `0.0`
- `expand_margin_right`: `float` = `0.0`
- `expand_margin_bottom`: `float` = `0.0`
- `shadow_color`: `Color` = `Color(0, 0, 0, 0.6)`
- `shadow_size`: `int` = `0`
- `shadow_offset`: `Vector2` = `Vector2(0, 0)`
- `anti_aliasing`: `bool` = `true`
- `anti_aliasing_size`: `float` = `1.0`

## `StyleBoxLine` : `StyleBox` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(0, 0, 0, 1)`
- `grow_begin`: `float` = `1.0`
- `grow_end`: `float` = `1.0`
- `thickness`: `int` = `1`
- `vertical`: `bool` = `false`

## `StyleBoxTexture` : `StyleBox` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `texture_margin_left`: `float` = `0.0`
- `texture_margin_top`: `float` = `0.0`
- `texture_margin_right`: `float` = `0.0`
- `texture_margin_bottom`: `float` = `0.0`
- `expand_margin_left`: `float` = `0.0`
- `expand_margin_top`: `float` = `0.0`
- `expand_margin_right`: `float` = `0.0`
- `expand_margin_bottom`: `float` = `0.0`
- `axis_stretch_horizontal`: `int enum(Stretch,Tile,Tile Fit)` = `0`
- `axis_stretch_vertical`: `int enum(Stretch,Tile,Tile Fit)` = `0`
- `region_rect`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `modulate_color`: `Color` = `Color(1, 1, 1, 1)`
- `draw_center`: `bool` = `true`

**Enums:**
- `AxisStretchMode`: AXIS_STRETCH_MODE_STRETCH=0, AXIS_STRETCH_MODE_TILE=1, AXIS_STRETCH_MODE_TILE_FIT=2

## `SyntaxHighlighter` : `Resource` `[instantiable]`

## `SystemFont` : `Font` `[instantiable]`

**Properties:**
- `font_names`: `PackedStringArray` = `PackedStringArray()`
- `font_italic`: `bool` = `false`
- `font_weight`: `int` = `400`
- `font_stretch`: `int` = `100`
- `antialiasing`: `int enum(None,Grayscale,LCD Subpixel)` = `1`
- `generate_mipmaps`: `bool` = `false`
- `disable_embedded_bitmaps`: `bool` = `true`
- `allow_system_fallback`: `bool` = `true`
- `force_autohinter`: `bool` = `false`
- `modulate_color_glyphs`: `bool` = `false`
- `hinting`: `int enum(None,Light,Normal)` = `1`
- `subpixel_positioning`: `int enum(Disabled,Auto,One Half of a Pixel,One Quarter of a Pixel)` = `1`
- `keep_rounding_remainders`: `bool` = `true`
- `multichannel_signed_distance_field`: `bool` = `false`
- `msdf_pixel_range`: `int` = `16`
- `msdf_size`: `int` = `48`
- `oversampling`: `float` = `0.0`

## `TLSOptions` : `RefCounted` `[abstract/singleton]`

## `TextLine` : `RefCounted` `[instantiable]`

**Properties:**
- `direction`: `int enum(Auto,Left-to-right,Right-to-left)` = `0`
- `orientation`: `int enum(Horizontal,Orientation)` = `0`
- `preserve_invalid`: `bool` = `true`
- `preserve_control`: `bool` = `false`
- `width`: `float` = `-1.0`
- `alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `flags`: `int flags(Kashida Justification,Word Justification,Trim Edge Spaces After Justification,Justify Only After Last Tab,Constrain Ellipsis)` = `3`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `3`
- `ellipsis_char`: `String` = `"…"`

## `TextParagraph` : `RefCounted` `[instantiable]`

**Properties:**
- `direction`: `int enum(Auto,Left-to-right,Right-to-left)` = `0`
- `custom_punctuation`: `String` = `""`
- `orientation`: `int enum(Horizontal,Orientation)` = `0`
- `preserve_invalid`: `bool` = `true`
- `preserve_control`: `bool` = `false`
- `alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `break_flags`: `int flags(Mandatory,Word Bound,Grapheme Bound,Adaptive,Trim Spaces)` = `3`
- `justification_flags`: `int flags(Kashida Justification:1,Word Justification:2,Trim Edge Spaces After Justification:4,Justify Only After Last Tab:8,Constrain Ellipsis:16,Skip Last Line:32,Skip Last Line With Visible Characters:64,Do Not Skip Single Line:128)` = `163`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `0`
- `ellipsis_char`: `String` = `"…"`
- `width`: `float` = `-1.0`
- `max_lines_visible`: `int` = `-1`
- `line_spacing`: `float` = `0.0`

## `Theme` : `Resource` `[instantiable]`

**Properties:**
- `default_base_scale`: `float` = `0.0`
- `default_font`: `Font`
- `default_font_size`: `int` = `-1`

**Enums:**
- `DataType`: DATA_TYPE_COLOR=0, DATA_TYPE_CONSTANT=1, DATA_TYPE_FONT=2, DATA_TYPE_FONT_SIZE=3, DATA_TYPE_ICON=4, DATA_TYPE_STYLEBOX=5, DATA_TYPE_SOUND=6, DATA_TYPE_MAX=7

## `Thread` : `RefCounted` `[instantiable]`

**Enums:**
- `Priority`: PRIORITY_LOW=0, PRIORITY_NORMAL=1, PRIORITY_HIGH=2

## `Translation` : `Resource` `[instantiable]`

**Properties:**
- `locale`: `String` = `"en"`
- `plural_rules_override`: `String` = `""`

## `TranslationDomain` : `RefCounted` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `pseudolocalization_enabled`: `bool` = `false`
- `pseudolocalization_accents_enabled`: `bool` = `true`
- `pseudolocalization_double_vowels_enabled`: `bool` = `false`
- `pseudolocalization_fake_bidi_enabled`: `bool` = `false`
- `pseudolocalization_override_enabled`: `bool` = `false`
- `pseudolocalization_skip_placeholders_enabled`: `bool` = `true`
- `pseudolocalization_expansion_ratio`: `float` = `0.0`
- `pseudolocalization_prefix`: `String` = `"["`
- `pseudolocalization_suffix`: `String` = `"]"`

## `TreeItem` : `Object` `[abstract/singleton]`

**Properties:**
- `collapsed`: `bool`
- `visible`: `bool`
- `disable_folding`: `bool`
- `custom_minimum_height`: `int`

**Enums:**
- `TreeCellMode`: CELL_MODE_STRING=0, CELL_MODE_CHECK=1, CELL_MODE_RANGE=2, CELL_MODE_ICON=3, CELL_MODE_CUSTOM=4

## `TriangleMesh` : `RefCounted` `[instantiable]`

## `UPNP` : `RefCounted` `[instantiable]`

**Properties:**
- `discover_multicast_if`: `String` = `""`
- `discover_local_port`: `int` = `0`
- `discover_ipv6`: `bool` = `false`

**Enums:**
- `UPNPResult`: UPNP_RESULT_SUCCESS=0, UPNP_RESULT_NOT_AUTHORIZED=1, UPNP_RESULT_PORT_MAPPING_NOT_FOUND=2, UPNP_RESULT_INCONSISTENT_PARAMETERS=3, UPNP_RESULT_NO_SUCH_ENTRY_IN_ARRAY=4, UPNP_RESULT_ACTION_FAILED=5, UPNP_RESULT_SRC_IP_WILDCARD_NOT_PERMITTED=6, UPNP_RESULT_EXT_PORT_WILDCARD_NOT_PERMITTED=7, UPNP_RESULT_INT_PORT_WILDCARD_NOT_PERMITTED=8, UPNP_RESULT_REMOTE_HOST_MUST_BE_WILDCARD=9, UPNP_RESULT_EXT_PORT_MUST_BE_WILDCARD=10, UPNP_RESULT_NO_PORT_MAPS_AVAILABLE=11, UPNP_RESULT_CONFLICT_WITH_OTHER_MECHANISM=12, UPNP_RESULT_CONFLICT_WITH_OTHER_MAPPING=13, UPNP_RESULT_SAME_PORT_VALUES_REQUIRED=14, UPNP_RESULT_ONLY_PERMANENT_LEASE_SUPPORTED=15, UPNP_RESULT_INVALID_GATEWAY=16, UPNP_RESULT_INVALID_PORT=17, UPNP_RESULT_INVALID_PROTOCOL=18, UPNP_RESULT_INVALID_DURATION=19, UPNP_RESULT_INVALID_ARGS=20, UPNP_RESULT_INVALID_RESPONSE=21, UPNP_RESULT_INVALID_PARAM=22, UPNP_RESULT_HTTP_ERROR=23, UPNP_RESULT_SOCKET_ERROR=24, UPNP_RESULT_MEM_ALLOC_ERROR=25, UPNP_RESULT_NO_GATEWAY=26, UPNP_RESULT_NO_DEVICES=27, UPNP_RESULT_UNKNOWN_ERROR=28

## `UPNPDevice` : `RefCounted` `[instantiable]`

**Properties:**
- `description_url`: `String` = `""`
- `service_type`: `String` = `""`
- `igd_control_url`: `String` = `""`
- `igd_service_type`: `String` = `""`
- `igd_our_addr`: `String` = `""`
- `igd_status`: `int` = `9`

**Enums:**
- `IGDStatus`: IGD_STATUS_OK=0, IGD_STATUS_HTTP_ERROR=1, IGD_STATUS_HTTP_EMPTY=2, IGD_STATUS_NO_URLS=3, IGD_STATUS_NO_IGD=4, IGD_STATUS_DISCONNECTED=5, IGD_STATUS_UNKNOWN_DEVICE=6, IGD_STATUS_INVALID_CONTROL=7, IGD_STATUS_MALLOC_ERROR=8, IGD_STATUS_UNKNOWN_ERROR=9

## `UndoRedo` : `Object` `[instantiable]`

**Properties:**
- `max_steps`: `int` = `0`

**Enums:**
- `MergeMode`: MERGE_DISABLE=0, MERGE_ENDS=1, MERGE_ALL=2

**Signals:** `version_changed()`

## `UniformSetCacheRD` : `Object` `[instantiable]`

## `VideoStream` : `Resource` `[instantiable]`

**Properties:**
- `file`: `String`

## `VideoStreamPlayback` : `Resource` `[instantiable]`

## `VideoStreamTheora` : `VideoStream` `[instantiable]`

## `VisualShaderGroup` : `Resource` `[instantiable]`

**Properties:**
- `group_name`: `String` = `"NodeGroup"`
- `input_port_count`: `int` = `0`
- `output_port_count`: `int` = `0`

## `WeakRef` : `RefCounted` `[instantiable]`

## `WebRTCDataChannel` : `PacketPeer` `[abstract/singleton]`

**Properties:**
- `write_mode`: `int`

**Enums:**
- `WriteMode`: WRITE_MODE_TEXT=0, WRITE_MODE_BINARY=1
- `ChannelState`: STATE_CONNECTING=0, STATE_OPEN=1, STATE_CLOSING=2, STATE_CLOSED=3

## `WebRTCDataChannelExtension` : `WebRTCDataChannel` `[instantiable]`

## `WebRTCMultiplayerPeer` : `MultiplayerPeer` `[instantiable]`

## `WebRTCPeerConnection` : `RefCounted` `[instantiable]`

**Enums:**
- `ConnectionState`: STATE_NEW=0, STATE_CONNECTING=1, STATE_CONNECTED=2, STATE_DISCONNECTED=3, STATE_FAILED=4, STATE_CLOSED=5
- `GatheringState`: GATHERING_STATE_NEW=0, GATHERING_STATE_GATHERING=1, GATHERING_STATE_COMPLETE=2
- `SignalingState`: SIGNALING_STATE_STABLE=0, SIGNALING_STATE_HAVE_LOCAL_OFFER=1, SIGNALING_STATE_HAVE_REMOTE_OFFER=2, SIGNALING_STATE_HAVE_LOCAL_PRANSWER=3, SIGNALING_STATE_HAVE_REMOTE_PRANSWER=4, SIGNALING_STATE_CLOSED=5

**Signals:** `session_description_created(type: String, sdp: String)`, `ice_candidate_created(media: String, index: int, name: String)`, `data_channel_received(channel: WebRTCDataChannel)`

## `WebRTCPeerConnectionExtension` : `WebRTCPeerConnection` `[instantiable]`

## `WebSocketMultiplayerPeer` : `MultiplayerPeer` `[instantiable]`

**Properties:**
- `supported_protocols`: `PackedStringArray` = `PackedStringArray()`
- `handshake_headers`: `PackedStringArray` = `PackedStringArray()`
- `inbound_buffer_size`: `int` = `65535`
- `outbound_buffer_size`: `int` = `65535`
- `handshake_timeout`: `float` = `3.0`
- `max_queued_packets`: `int` = `4096`

## `WebSocketPeer` : `PacketPeer` `[instantiable]`

**Properties:**
- `supported_protocols`: `PackedStringArray` = `PackedStringArray()`
- `handshake_headers`: `PackedStringArray` = `PackedStringArray()`
- `inbound_buffer_size`: `int` = `65535`
- `outbound_buffer_size`: `int` = `65535`
- `max_queued_packets`: `int` = `4096`
- `heartbeat_interval`: `int` = `0.0`

**Enums:**
- `WriteMode`: WRITE_MODE_TEXT=0, WRITE_MODE_BINARY=1
- `State`: STATE_CONNECTING=0, STATE_OPEN=1, STATE_CLOSING=2, STATE_CLOSED=3

## `WebXRInterface` : `XRInterface` `[abstract/singleton]`

**Properties:**
- `session_mode`: `String`
- `required_features`: `String`
- `optional_features`: `String`
- `requested_reference_space_types`: `String`
- `disable_webxr_layers`: `bool`
- `reference_space_type`: `String`
- `enabled_features`: `String`
- `visibility_state`: `String`

**Enums:**
- `TargetRayMode`: TARGET_RAY_MODE_UNKNOWN=0, TARGET_RAY_MODE_GAZE=1, TARGET_RAY_MODE_TRACKED_POINTER=2, TARGET_RAY_MODE_SCREEN=3

**Signals:** `session_supported(session_mode: String, supported: bool)`, `session_started()`, `session_ended()`, `session_failed(message: String)`, `selectstart(input_source_id: int)`, `select(input_source_id: int)`, `selectend(input_source_id: int)`, `squeezestart(input_source_id: int)`, `squeeze(input_source_id: int)`, `squeezeend(input_source_id: int)`, `visibility_state_changed()`, `reference_space_reset()`, `display_refresh_rate_changed()`

## `X509Certificate` : `Resource` `[instantiable]`

## `XMLParser` : `RefCounted` `[instantiable]`

**Enums:**
- `NodeType`: NODE_NONE=0, NODE_ELEMENT=1, NODE_ELEMENT_END=2, NODE_TEXT=3, NODE_COMMENT=4, NODE_CDATA=5, NODE_UNKNOWN=6

## `XRBodyTracker` : `XRPositionalTracker` `[instantiable]`

**Properties:**
- `has_tracking_data`: `bool`
- `body_flags`: `int flags(Upper Body,Lower Body,Hands)`

**Enums:**
- `BodyFlags`: BODY_FLAG_UPPER_BODY_SUPPORTED=1, BODY_FLAG_LOWER_BODY_SUPPORTED=2, BODY_FLAG_HANDS_SUPPORTED=4
- `Joint`: JOINT_ROOT=0, JOINT_HIPS=1, JOINT_SPINE=2, JOINT_CHEST=3, JOINT_UPPER_CHEST=4, JOINT_NECK=5, JOINT_HEAD=6, JOINT_HEAD_TIP=7, JOINT_LEFT_SHOULDER=8, JOINT_LEFT_UPPER_ARM=9, JOINT_LEFT_LOWER_ARM=10, JOINT_RIGHT_SHOULDER=11, JOINT_RIGHT_UPPER_ARM=12, JOINT_RIGHT_LOWER_ARM=13, JOINT_LEFT_UPPER_LEG=14, JOINT_LEFT_LOWER_LEG=15, JOINT_LEFT_FOOT=16, JOINT_LEFT_TOES=17, JOINT_RIGHT_UPPER_LEG=18, JOINT_RIGHT_LOWER_LEG=19, JOINT_RIGHT_FOOT=20, JOINT_RIGHT_TOES=21, JOINT_LEFT_HAND=22, JOINT_LEFT_PALM=23, JOINT_LEFT_WRIST=24, JOINT_LEFT_THUMB_METACARPAL=25, JOINT_LEFT_THUMB_PHALANX_PROXIMAL=26, JOINT_LEFT_THUMB_PHALANX_DISTAL=27, JOINT_LEFT_THUMB_TIP=28, JOINT_LEFT_INDEX_FINGER_METACARPAL=29, JOINT_LEFT_INDEX_FINGER_PHALANX_PROXIMAL=30, JOINT_LEFT_INDEX_FINGER_PHALANX_INTERMEDIATE=31, JOINT_LEFT_INDEX_FINGER_PHALANX_DISTAL=32, JOINT_LEFT_INDEX_FINGER_TIP=33, JOINT_LEFT_MIDDLE_FINGER_METACARPAL=34, JOINT_LEFT_MIDDLE_FINGER_PHALANX_PROXIMAL=35, JOINT_LEFT_MIDDLE_FINGER_PHALANX_INTERMEDIATE=36, JOINT_LEFT_MIDDLE_FINGER_PHALANX_DISTAL=37, JOINT_LEFT_MIDDLE_FINGER_TIP=38, JOINT_LEFT_RING_FINGER_METACARPAL=39, JOINT_LEFT_RING_FINGER_PHALANX_PROXIMAL=40, JOINT_LEFT_RING_FINGER_PHALANX_INTERMEDIATE=41, JOINT_LEFT_RING_FINGER_PHALANX_DISTAL=42, JOINT_LEFT_RING_FINGER_TIP=43, JOINT_LEFT_PINKY_FINGER_METACARPAL=44, JOINT_LEFT_PINKY_FINGER_PHALANX_PROXIMAL=45, JOINT_LEFT_PINKY_FINGER_PHALANX_INTERMEDIATE=46, JOINT_LEFT_PINKY_FINGER_PHALANX_DISTAL=47, JOINT_LEFT_PINKY_FINGER_TIP=48, JOINT_RIGHT_HAND=49, JOINT_RIGHT_PALM=50, JOINT_RIGHT_WRIST=51, JOINT_RIGHT_THUMB_METACARPAL=52, JOINT_RIGHT_THUMB_PHALANX_PROXIMAL=53, JOINT_RIGHT_THUMB_PHALANX_DISTAL=54, JOINT_RIGHT_THUMB_TIP=55, JOINT_RIGHT_INDEX_FINGER_METACARPAL=56, JOINT_RIGHT_INDEX_FINGER_PHALANX_PROXIMAL=57, JOINT_RIGHT_INDEX_FINGER_PHALANX_INTERMEDIATE=58, JOINT_RIGHT_INDEX_FINGER_PHALANX_DISTAL=59, JOINT_RIGHT_INDEX_FINGER_TIP=60, JOINT_RIGHT_MIDDLE_FINGER_METACARPAL=61, JOINT_RIGHT_MIDDLE_FINGER_PHALANX_PROXIMAL=62, JOINT_RIGHT_MIDDLE_FINGER_PHALANX_INTERMEDIATE=63, JOINT_RIGHT_MIDDLE_FINGER_PHALANX_DISTAL=64, JOINT_RIGHT_MIDDLE_FINGER_TIP=65, JOINT_RIGHT_RING_FINGER_METACARPAL=66, JOINT_RIGHT_RING_FINGER_PHALANX_PROXIMAL=67, JOINT_RIGHT_RING_FINGER_PHALANX_INTERMEDIATE=68, JOINT_RIGHT_RING_FINGER_PHALANX_DISTAL=69, JOINT_RIGHT_RING_FINGER_TIP=70, JOINT_RIGHT_PINKY_FINGER_METACARPAL=71, JOINT_RIGHT_PINKY_FINGER_PHALANX_PROXIMAL=72, JOINT_RIGHT_PINKY_FINGER_PHALANX_INTERMEDIATE=73, JOINT_RIGHT_PINKY_FINGER_PHALANX_DISTAL=74, JOINT_RIGHT_PINKY_FINGER_TIP=75, JOINT_LOWER_CHEST=76, JOINT_LEFT_SCAPULA=77, JOINT_LEFT_WRIST_TWIST=78, JOINT_RIGHT_SCAPULA=79, JOINT_RIGHT_WRIST_TWIST=80, JOINT_LEFT_FOOT_TWIST=81, JOINT_LEFT_HEEL=82, JOINT_LEFT_MIDDLE_FOOT=83, JOINT_RIGHT_FOOT_TWIST=84, JOINT_RIGHT_HEEL=85, JOINT_RIGHT_MIDDLE_FOOT=86, JOINT_MAX=87
- `JointFlags`: JOINT_FLAG_ORIENTATION_VALID=1, JOINT_FLAG_ORIENTATION_TRACKED=2, JOINT_FLAG_POSITION_VALID=4, JOINT_FLAG_POSITION_TRACKED=8

## `XRControllerTracker` : `XRPositionalTracker` `[instantiable]`

## `XRFaceTracker` : `XRTracker` `[instantiable]`

**Properties:**
- `blend_shapes`: `PackedFloat32Array`

**Enums:**
- `BlendShapeEntry`: FT_EYE_LOOK_OUT_RIGHT=0, FT_EYE_LOOK_IN_RIGHT=1, FT_EYE_LOOK_UP_RIGHT=2, FT_EYE_LOOK_DOWN_RIGHT=3, FT_EYE_LOOK_OUT_LEFT=4, FT_EYE_LOOK_IN_LEFT=5, FT_EYE_LOOK_UP_LEFT=6, FT_EYE_LOOK_DOWN_LEFT=7, FT_EYE_CLOSED_RIGHT=8, FT_EYE_CLOSED_LEFT=9, FT_EYE_SQUINT_RIGHT=10, FT_EYE_SQUINT_LEFT=11, FT_EYE_WIDE_RIGHT=12, FT_EYE_WIDE_LEFT=13, FT_EYE_DILATION_RIGHT=14, FT_EYE_DILATION_LEFT=15, FT_EYE_CONSTRICT_RIGHT=16, FT_EYE_CONSTRICT_LEFT=17, FT_BROW_PINCH_RIGHT=18, FT_BROW_PINCH_LEFT=19, FT_BROW_LOWERER_RIGHT=20, FT_BROW_LOWERER_LEFT=21, FT_BROW_INNER_UP_RIGHT=22, FT_BROW_INNER_UP_LEFT=23, FT_BROW_OUTER_UP_RIGHT=24, FT_BROW_OUTER_UP_LEFT=25, FT_NOSE_SNEER_RIGHT=26, FT_NOSE_SNEER_LEFT=27, FT_NASAL_DILATION_RIGHT=28, FT_NASAL_DILATION_LEFT=29, FT_NASAL_CONSTRICT_RIGHT=30, FT_NASAL_CONSTRICT_LEFT=31, FT_CHEEK_SQUINT_RIGHT=32, FT_CHEEK_SQUINT_LEFT=33, FT_CHEEK_PUFF_RIGHT=34, FT_CHEEK_PUFF_LEFT=35, FT_CHEEK_SUCK_RIGHT=36, FT_CHEEK_SUCK_LEFT=37, FT_JAW_OPEN=38, FT_MOUTH_CLOSED=39, FT_JAW_RIGHT=40, FT_JAW_LEFT=41, FT_JAW_FORWARD=42, FT_JAW_BACKWARD=43, FT_JAW_CLENCH=44, FT_JAW_MANDIBLE_RAISE=45, FT_LIP_SUCK_UPPER_RIGHT=46, FT_LIP_SUCK_UPPER_LEFT=47, FT_LIP_SUCK_LOWER_RIGHT=48, FT_LIP_SUCK_LOWER_LEFT=49, FT_LIP_SUCK_CORNER_RIGHT=50, FT_LIP_SUCK_CORNER_LEFT=51, FT_LIP_FUNNEL_UPPER_RIGHT=52, FT_LIP_FUNNEL_UPPER_LEFT=53, FT_LIP_FUNNEL_LOWER_RIGHT=54, FT_LIP_FUNNEL_LOWER_LEFT=55, FT_LIP_PUCKER_UPPER_RIGHT=56, FT_LIP_PUCKER_UPPER_LEFT=57, FT_LIP_PUCKER_LOWER_RIGHT=58, FT_LIP_PUCKER_LOWER_LEFT=59, FT_MOUTH_UPPER_UP_RIGHT=60, FT_MOUTH_UPPER_UP_LEFT=61, FT_MOUTH_LOWER_DOWN_RIGHT=62, FT_MOUTH_LOWER_DOWN_LEFT=63, FT_MOUTH_UPPER_DEEPEN_RIGHT=64, FT_MOUTH_UPPER_DEEPEN_LEFT=65, FT_MOUTH_UPPER_RIGHT=66, FT_MOUTH_UPPER_LEFT=67, FT_MOUTH_LOWER_RIGHT=68, FT_MOUTH_LOWER_LEFT=69, FT_MOUTH_CORNER_PULL_RIGHT=70, FT_MOUTH_CORNER_PULL_LEFT=71, FT_MOUTH_CORNER_SLANT_RIGHT=72, FT_MOUTH_CORNER_SLANT_LEFT=73, FT_MOUTH_FROWN_RIGHT=74, FT_MOUTH_FROWN_LEFT=75, FT_MOUTH_STRETCH_RIGHT=76, FT_MOUTH_STRETCH_LEFT=77, FT_MOUTH_DIMPLE_RIGHT=78, FT_MOUTH_DIMPLE_LEFT=79, FT_MOUTH_RAISER_UPPER=80, FT_MOUTH_RAISER_LOWER=81, FT_MOUTH_PRESS_RIGHT=82, FT_MOUTH_PRESS_LEFT=83, FT_MOUTH_TIGHTENER_RIGHT=84, FT_MOUTH_TIGHTENER_LEFT=85, FT_TONGUE_OUT=86, FT_TONGUE_UP=87, FT_TONGUE_DOWN=88, FT_TONGUE_RIGHT=89, FT_TONGUE_LEFT=90, FT_TONGUE_ROLL=91, FT_TONGUE_BLEND_DOWN=92, FT_TONGUE_CURL_UP=93, FT_TONGUE_SQUISH=94, FT_TONGUE_FLAT=95, FT_TONGUE_TWIST_RIGHT=96, FT_TONGUE_TWIST_LEFT=97, FT_SOFT_PALATE_CLOSE=98, FT_THROAT_SWALLOW=99, FT_NECK_FLEX_RIGHT=100, FT_NECK_FLEX_LEFT=101, FT_EYE_CLOSED=102, FT_EYE_WIDE=103, FT_EYE_SQUINT=104, FT_EYE_DILATION=105, FT_EYE_CONSTRICT=106, FT_BROW_DOWN_RIGHT=107, FT_BROW_DOWN_LEFT=108, FT_BROW_DOWN=109, FT_BROW_UP_RIGHT=110, FT_BROW_UP_LEFT=111, FT_BROW_UP=112, FT_NOSE_SNEER=113, FT_NASAL_DILATION=114, FT_NASAL_CONSTRICT=115, FT_CHEEK_PUFF=116, FT_CHEEK_SUCK=117, FT_CHEEK_SQUINT=118, FT_LIP_SUCK_UPPER=119, FT_LIP_SUCK_LOWER=120, FT_LIP_SUCK=121, FT_LIP_FUNNEL_UPPER=122, FT_LIP_FUNNEL_LOWER=123, FT_LIP_FUNNEL=124, FT_LIP_PUCKER_UPPER=125, FT_LIP_PUCKER_LOWER=126, FT_LIP_PUCKER=127, FT_MOUTH_UPPER_UP=128, FT_MOUTH_LOWER_DOWN=129, FT_MOUTH_OPEN=130, FT_MOUTH_RIGHT=131, FT_MOUTH_LEFT=132, FT_MOUTH_SMILE_RIGHT=133, FT_MOUTH_SMILE_LEFT=134, FT_MOUTH_SMILE=135, FT_MOUTH_SAD_RIGHT=136, FT_MOUTH_SAD_LEFT=137, FT_MOUTH_SAD=138, FT_MOUTH_STRETCH=139, FT_MOUTH_DIMPLE=140, FT_MOUTH_TIGHTENER=141, FT_MOUTH_PRESS=142, FT_MAX=143

## `XRHandTracker` : `XRPositionalTracker` `[instantiable]`

**Properties:**
- `has_tracking_data`: `bool`
- `hand_tracking_source`: `int enum(Unknown,Unobstructed,Controller)`

**Enums:**
- `HandTrackingSource`: HAND_TRACKING_SOURCE_UNKNOWN=0, HAND_TRACKING_SOURCE_UNOBSTRUCTED=1, HAND_TRACKING_SOURCE_CONTROLLER=2, HAND_TRACKING_SOURCE_NOT_TRACKED=3, HAND_TRACKING_SOURCE_MAX=4
- `HandJoint`: HAND_JOINT_PALM=0, HAND_JOINT_WRIST=1, HAND_JOINT_THUMB_METACARPAL=2, HAND_JOINT_THUMB_PHALANX_PROXIMAL=3, HAND_JOINT_THUMB_PHALANX_DISTAL=4, HAND_JOINT_THUMB_TIP=5, HAND_JOINT_INDEX_FINGER_METACARPAL=6, HAND_JOINT_INDEX_FINGER_PHALANX_PROXIMAL=7, HAND_JOINT_INDEX_FINGER_PHALANX_INTERMEDIATE=8, HAND_JOINT_INDEX_FINGER_PHALANX_DISTAL=9, HAND_JOINT_INDEX_FINGER_TIP=10, HAND_JOINT_MIDDLE_FINGER_METACARPAL=11, HAND_JOINT_MIDDLE_FINGER_PHALANX_PROXIMAL=12, HAND_JOINT_MIDDLE_FINGER_PHALANX_INTERMEDIATE=13, HAND_JOINT_MIDDLE_FINGER_PHALANX_DISTAL=14, HAND_JOINT_MIDDLE_FINGER_TIP=15, HAND_JOINT_RING_FINGER_METACARPAL=16, HAND_JOINT_RING_FINGER_PHALANX_PROXIMAL=17, HAND_JOINT_RING_FINGER_PHALANX_INTERMEDIATE=18, HAND_JOINT_RING_FINGER_PHALANX_DISTAL=19, HAND_JOINT_RING_FINGER_TIP=20, HAND_JOINT_PINKY_FINGER_METACARPAL=21, HAND_JOINT_PINKY_FINGER_PHALANX_PROXIMAL=22, HAND_JOINT_PINKY_FINGER_PHALANX_INTERMEDIATE=23, HAND_JOINT_PINKY_FINGER_PHALANX_DISTAL=24, HAND_JOINT_PINKY_FINGER_TIP=25, HAND_JOINT_MAX=26
- `HandJointFlags`: HAND_JOINT_FLAG_ORIENTATION_VALID=1, HAND_JOINT_FLAG_ORIENTATION_TRACKED=2, HAND_JOINT_FLAG_POSITION_VALID=4, HAND_JOINT_FLAG_POSITION_TRACKED=8, HAND_JOINT_FLAG_LINEAR_VELOCITY_VALID=16, HAND_JOINT_FLAG_ANGULAR_VELOCITY_VALID=32

## `XRInterface` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `interface_is_primary`: `bool`
- `xr_play_area_mode`: `int enum(Unknown,3DOF,Sitting,Roomscale,Stage)`
- `environment_blend_mode`: `int`
- `ar_is_anchor_detection_enabled`: `bool`

**Enums:**
- `Capabilities`: XR_NONE=0, XR_MONO=1, XR_STEREO=2, XR_QUAD=4, XR_VR=8, XR_AR=16, XR_EXTERNAL=32
- `TrackingStatus`: XR_NORMAL_TRACKING=0, XR_EXCESSIVE_MOTION=1, XR_INSUFFICIENT_FEATURES=2, XR_UNKNOWN_TRACKING=3, XR_NOT_TRACKING=4
- `PlayAreaMode`: XR_PLAY_AREA_UNKNOWN=0, XR_PLAY_AREA_3DOF=1, XR_PLAY_AREA_SITTING=2, XR_PLAY_AREA_ROOMSCALE=3, XR_PLAY_AREA_STAGE=4, XR_PLAY_AREA_CUSTOM=2147483647
- `EnvironmentBlendMode`: XR_ENV_BLEND_MODE_OPAQUE=0, XR_ENV_BLEND_MODE_ADDITIVE=1, XR_ENV_BLEND_MODE_ALPHA_BLEND=2
- `VRSTextureFormat`: XR_VRS_TEXTURE_FORMAT_UNIFIED=0, XR_VRS_TEXTURE_FORMAT_FRAGMENT_SHADING_RATE=1, XR_VRS_TEXTURE_FORMAT_FRAGMENT_DENSITY_MAP=2, XR_VRS_TEXTURE_FORMAT_RASTERIZATION_RATE_MAP=3

**Signals:** `play_area_changed(mode: int)`

## `XRInterfaceExtension` : `XRInterface` `[instantiable]`

## `XRPose` : `RefCounted` `[instantiable]`

**Properties:**
- `has_tracking_data`: `bool`
- `name`: `String`
- `transform`: `String`
- `linear_velocity`: `String`
- `angular_velocity`: `String`
- `tracking_confidence`: `int`

**Enums:**
- `TrackingConfidence`: XR_TRACKING_CONFIDENCE_NONE=0, XR_TRACKING_CONFIDENCE_LOW=1, XR_TRACKING_CONFIDENCE_HIGH=2

## `XRPositionalTracker` : `XRTracker` `[instantiable]`

**Properties:**
- `profile`: `String`
- `hand`: `int enum(Unknown,Left,Right)`

**Enums:**
- `TrackerHand`: TRACKER_HAND_UNKNOWN=0, TRACKER_HAND_LEFT=1, TRACKER_HAND_RIGHT=2, TRACKER_HAND_MAX=3

**Signals:** `pose_changed(pose: XRPose)`, `pose_lost_tracking(pose: XRPose)`, `button_pressed(action_name: String)`, `button_released(action_name: String)`, `input_float_changed(action_name: String, value: float)`, `input_vector2_changed(action_name: String, vector: Vector2)`, `profile_changed(role: String)`

## `XRTracker` : `RefCounted` `[abstract/singleton]`

**Properties:**
- `type`: `int`
- `name`: `String`
- `description`: `String`

## `XRVRS` : `Object` `[instantiable]`

**Properties:**
- `vrs_min_radius`: `float`
- `vrs_strength`: `float`
- `vrs_render_region`: `Rect2i`

## `ZIPPacker` : `RefCounted` `[instantiable]`

**Properties:**
- `compression_level`: `int` = `-1`

**Enums:**
- `ZipAppend`: APPEND_CREATE=0, APPEND_CREATEAFTER=1, APPEND_ADDINZIP=2
- `CompressionLevel`: COMPRESSION_DEFAULT=-1, COMPRESSION_NONE=0, COMPRESSION_FAST=1, COMPRESSION_BEST=9

## `ZIPReader` : `RefCounted` `[instantiable]`

