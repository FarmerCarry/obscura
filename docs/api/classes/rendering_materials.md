# Runtime ClassDB Reference: Rendering, Meshes, Materials, Shaders & Textures (`rendering_materials`)

Primitive/Array/MultiMesh, Standard/ORM/Shader/CanvasItem materials, shaders, textures, images, environments, and skies. (**215** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Resource Compositions

| Resource | Property | Expected Type |
| :--- | :--- | :--- |
| `StandardMaterial3D` | `albedo_color`, `albedo_texture`, `metallic`, `roughness`, `emission` | `Color` (`[r,g,b,a]` or `#rrggbb`), `Texture2D`, `float` |
| `ShaderMaterial` | `shader`, `shader_parameter/<name>` | `Shader` (`.gdshader`, validated via `script.validate`) |
| `Environment` | `background_mode` (`2`=Sky), `sky`, `ambient_light_source` | `Sky` with `ProceduralSkyMaterial` |

## `AnimatedTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `frames`: `int` = `1`
- `pause`: `bool` = `false`
- `one_shot`: `bool` = `false`
- `speed_scale`: `float` = `1.0`

## `ArrayMesh` : `Mesh` `[instantiable]`

**Properties:**
- `blend_shape_mode`: `int enum(Normalized,Relative)` = `1`
- `custom_aabb`: `AABB` = `AABB(0, 0, 0, 0, 0, 0)`
- `shadow_mesh`: `ArrayMesh`

## `ArrayOccluder3D` : `Occluder3D` `[instantiable]`

**Properties:**
- `vertices`: `PackedVector3Array` = `PackedVector3Array()`
- `indices`: `PackedInt32Array` = `PackedInt32Array()`

## `AtlasTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `atlas`: `Texture2D`
- `region`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `margin`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `filter_clip`: `bool` = `false`

## `BaseMaterial3D` : `Material` `[abstract/singleton]`

**Properties:**
- `transparency`: `int enum(Disabled,Alpha,Alpha Scissor,Alpha Hash,Depth Pre-Pass)`
- `alpha_scissor_threshold`: `float`
- `alpha_hash_scale`: `float`
- `alpha_antialiasing_mode`: `int enum(Disabled,Alpha Edge Blend,Alpha Edge Clip)`
- `alpha_antialiasing_edge`: `float`
- `blend_mode`: `int enum(Mix,Add,Subtract,Multiply,Premultiplied Alpha)`
- `cull_mode`: `int enum(Back,Front,Disabled)`
- `depth_draw_mode`: `int enum(Opaque Only,Always,Never)`
- `no_depth_test`: `bool`
- `depth_test`: `int enum(Default,Inverted)`
- `shading_mode`: `int enum(Unshaded,Per-Pixel,Per-Vertex)`
- `diffuse_mode`: `int enum(Burley,Lambert,Lambert Wrap,Toon)`
- `specular_mode`: `int enum(SchlickGGX,Toon,Disabled)`
- `disable_ambient_light`: `bool`
- `disable_fog`: `bool`
- `disable_specular_occlusion`: `bool`
- `vertex_color_use_as_albedo`: `bool`
- `vertex_color_is_srgb`: `bool`
- `albedo_color`: `Color`
- `albedo_texture`: `Texture2D`
- `albedo_texture_force_srgb`: `bool`
- `albedo_texture_msdf`: `bool`
- `orm_texture`: `Texture2D`
- `metallic`: `float`
- `metallic_specular`: `float`
- `metallic_texture`: `Texture2D`
- `metallic_texture_channel`: `int enum(Red,Green,Blue,Alpha,Gray)`
- `roughness`: `float`
- `roughness_texture`: `Texture2D`
- `roughness_texture_channel`: `int enum(Red,Green,Blue,Alpha,Gray)`
- `emission_enabled`: `bool`
- `emission`: `Color`
- `emission_energy_multiplier`: `float`
- `emission_intensity`: `float`
- `emission_operator`: `int enum(Add,Multiply)`
- `emission_on_uv2`: `bool`
- `emission_texture`: `Texture2D`
- `normal_enabled`: `bool`
- `normal_scale`: `float`
- `normal_texture`: `Texture2D`
- `bent_normal_enabled`: `bool`
- `bent_normal_texture`: `Texture2D`
- `rim_enabled`: `bool`
- `rim`: `float`
- `rim_tint`: `float`
- `rim_texture`: `Texture2D`
- `clearcoat_enabled`: `bool`
- `clearcoat`: `float`
- `clearcoat_roughness`: `float`
- `clearcoat_texture`: `Texture2D`
- `anisotropy_enabled`: `bool`
- `anisotropy`: `float`
- `anisotropy_flowmap`: `Texture2D`
- `ao_enabled`: `bool`
- `ao_light_affect`: `float`
- `ao_texture`: `Texture2D`
- `ao_on_uv2`: `bool`
- `ao_texture_channel`: `int enum(Red,Green,Blue,Alpha,Gray)`
- `heightmap_enabled`: `bool`
- `heightmap_scale`: `float`
- `heightmap_deep_parallax`: `bool`
- `heightmap_min_layers`: `int`
- `heightmap_max_layers`: `int`
- `heightmap_flip_tangent`: `bool`
- `heightmap_flip_binormal`: `bool`
- `heightmap_texture`: `Texture2D`
- `heightmap_flip_texture`: `bool`
- `subsurf_scatter_enabled`: `bool`
- `subsurf_scatter_strength`: `float`
- `subsurf_scatter_skin_mode`: `bool`
- `subsurf_scatter_texture`: `Texture2D`
- `subsurf_scatter_transmittance_enabled`: `bool`
- `subsurf_scatter_transmittance_color`: `Color`
- `subsurf_scatter_transmittance_texture`: `Texture2D`
- `subsurf_scatter_transmittance_depth`: `float`
- `subsurf_scatter_transmittance_boost`: `float`
- `backlight_enabled`: `bool`
- `backlight`: `Color`
- `backlight_texture`: `Texture2D`
- `refraction_enabled`: `bool`
- `refraction_scale`: `float`
- `refraction_texture`: `Texture2D`
- `refraction_texture_channel`: `int enum(Red,Green,Blue,Alpha,Gray)`
- `detail_enabled`: `bool`
- `detail_mask`: `Texture2D`
- `detail_blend_mode`: `int enum(Mix,Add,Subtract,Multiply)`
- `detail_uv_layer`: `int enum(UV1,UV2)`
- `detail_albedo`: `Texture2D`
- `detail_normal`: `Texture2D`
- `uv1_scale`: `Vector3`
- `uv1_offset`: `Vector3`
- `uv1_triplanar`: `bool`
- `uv1_triplanar_sharpness`: `float`
- `uv1_world_triplanar`: `bool`
- `uv2_scale`: `Vector3`
- `uv2_offset`: `Vector3`
- `uv2_triplanar`: `bool`
- `uv2_triplanar_sharpness`: `float`
- `uv2_world_triplanar`: `bool`
- `texture_filter`: `int enum(Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)`
- `texture_repeat`: `bool`
- `disable_receive_shadows`: `bool`
- `shadow_to_opacity`: `bool`
- `billboard_mode`: `int enum(Disabled,Enabled,Y-Billboard,Particle Billboard)`
- `billboard_keep_scale`: `bool`
- `particles_anim_enabled`: `bool`
- `particles_anim_h_frames`: `int`
- `particles_anim_v_frames`: `int`
- `particles_anim_loop`: `bool`
- `grow`: `bool`
- `grow_amount`: `float`
- `fixed_size`: `bool`
- `use_point_size`: `bool`
- `point_size`: `float`
- `use_particle_trails`: `bool`
- `use_z_clip_scale`: `bool`
- `z_clip_scale`: `float`
- `use_fov_override`: `bool`
- `fov_override`: `float`
- `proximity_fade_enabled`: `bool`
- `proximity_fade_distance`: `float`
- `msdf_pixel_range`: `float`
- `msdf_outline_size`: `float`
- `distance_fade_mode`: `int enum(Disabled,PixelAlpha,PixelDither,ObjectDither)`
- `distance_fade_min_distance`: `float`
- `distance_fade_max_distance`: `float`
- `stencil_mode`: `int enum(Disabled,Outline,X-Ray,Custom)`
- `stencil_flags`: `int flags(Read,Write,Write Depth Fail)`
- `stencil_compare`: `int enum(Always,Less,Equal,Less Or Equal,Greater,Not Equal,Greater Or Equal)`
- `stencil_reference`: `int`
- `stencil_color`: `Color`
- `stencil_outline_thickness`: `float`

**Enums:**
- `TextureParam`: TEXTURE_ALBEDO=0, TEXTURE_METALLIC=1, TEXTURE_ROUGHNESS=2, TEXTURE_EMISSION=3, TEXTURE_NORMAL=4, TEXTURE_BENT_NORMAL=18, TEXTURE_RIM=5, TEXTURE_CLEARCOAT=6, TEXTURE_FLOWMAP=7, TEXTURE_AMBIENT_OCCLUSION=8, TEXTURE_HEIGHTMAP=9, TEXTURE_SUBSURFACE_SCATTERING=10, TEXTURE_SUBSURFACE_TRANSMITTANCE=11, TEXTURE_BACKLIGHT=12, TEXTURE_REFRACTION=13, TEXTURE_DETAIL_MASK=14, TEXTURE_DETAIL_ALBEDO=15, TEXTURE_DETAIL_NORMAL=16, TEXTURE_ORM=17, TEXTURE_MAX=19
- `TextureFilter`: TEXTURE_FILTER_NEAREST=0, TEXTURE_FILTER_LINEAR=1, TEXTURE_FILTER_NEAREST_WITH_MIPMAPS=2, TEXTURE_FILTER_LINEAR_WITH_MIPMAPS=3, TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC=4, TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC=5, TEXTURE_FILTER_MAX=6
- `DetailUV`: DETAIL_UV_1=0, DETAIL_UV_2=1
- `Transparency`: TRANSPARENCY_DISABLED=0, TRANSPARENCY_ALPHA=1, TRANSPARENCY_ALPHA_SCISSOR=2, TRANSPARENCY_ALPHA_HASH=3, TRANSPARENCY_ALPHA_DEPTH_PRE_PASS=4, TRANSPARENCY_MAX=5
- `ShadingMode`: SHADING_MODE_UNSHADED=0, SHADING_MODE_PER_PIXEL=1, SHADING_MODE_PER_VERTEX=2, SHADING_MODE_MAX=3
- `Feature`: FEATURE_EMISSION=0, FEATURE_NORMAL_MAPPING=1, FEATURE_RIM=2, FEATURE_CLEARCOAT=3, FEATURE_ANISOTROPY=4, FEATURE_AMBIENT_OCCLUSION=5, FEATURE_HEIGHT_MAPPING=6, FEATURE_SUBSURFACE_SCATTERING=7, FEATURE_SUBSURFACE_TRANSMITTANCE=8, FEATURE_BACKLIGHT=9, FEATURE_REFRACTION=10, FEATURE_DETAIL=11, FEATURE_BENT_NORMAL_MAPPING=12, FEATURE_PARTICLES_ANIMATION=13, FEATURE_MAX=14
- `BlendMode`: BLEND_MODE_MIX=0, BLEND_MODE_ADD=1, BLEND_MODE_SUB=2, BLEND_MODE_MUL=3, BLEND_MODE_PREMULT_ALPHA=4
- `AlphaAntiAliasing`: ALPHA_ANTIALIASING_OFF=0, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE=1, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE=2
- `DepthDrawMode`: DEPTH_DRAW_OPAQUE_ONLY=0, DEPTH_DRAW_ALWAYS=1, DEPTH_DRAW_DISABLED=2
- `DepthTest`: DEPTH_TEST_DEFAULT=0, DEPTH_TEST_INVERTED=1
- `CullMode`: CULL_BACK=0, CULL_FRONT=1, CULL_DISABLED=2
- `Flags`: FLAG_DISABLE_DEPTH_TEST=0, FLAG_ALBEDO_FROM_VERTEX_COLOR=1, FLAG_SRGB_VERTEX_COLOR=2, FLAG_USE_POINT_SIZE=3, FLAG_FIXED_SIZE=4, FLAG_BILLBOARD_KEEP_SCALE=5, FLAG_UV1_USE_TRIPLANAR=6, FLAG_UV2_USE_TRIPLANAR=7, FLAG_UV1_USE_WORLD_TRIPLANAR=8, FLAG_UV2_USE_WORLD_TRIPLANAR=9, FLAG_AO_ON_UV2=10, FLAG_EMISSION_ON_UV2=11, FLAG_ALBEDO_TEXTURE_FORCE_SRGB=12, FLAG_DONT_RECEIVE_SHADOWS=13, FLAG_DISABLE_AMBIENT_LIGHT=14, FLAG_USE_SHADOW_TO_OPACITY=15, FLAG_USE_TEXTURE_REPEAT=16, FLAG_INVERT_HEIGHTMAP=17, FLAG_SUBSURFACE_MODE_SKIN=18, FLAG_PARTICLE_TRAILS_MODE=19, FLAG_ALBEDO_TEXTURE_MSDF=20, FLAG_DISABLE_FOG=21, FLAG_DISABLE_SPECULAR_OCCLUSION=22, FLAG_USE_Z_CLIP_SCALE=23, FLAG_USE_FOV_OVERRIDE=24, FLAG_MAX=25
- `DiffuseMode`: DIFFUSE_BURLEY=0, DIFFUSE_LAMBERT=1, DIFFUSE_LAMBERT_WRAP=2, DIFFUSE_TOON=3
- `SpecularMode`: SPECULAR_SCHLICK_GGX=0, SPECULAR_TOON=1, SPECULAR_DISABLED=2
- `BillboardMode`: BILLBOARD_DISABLED=0, BILLBOARD_ENABLED=1, BILLBOARD_FIXED_Y=2, BILLBOARD_PARTICLES=3
- `TextureChannel`: TEXTURE_CHANNEL_RED=0, TEXTURE_CHANNEL_GREEN=1, TEXTURE_CHANNEL_BLUE=2, TEXTURE_CHANNEL_ALPHA=3, TEXTURE_CHANNEL_GRAYSCALE=4
- `EmissionOperator`: EMISSION_OP_ADD=0, EMISSION_OP_MULTIPLY=1
- `DistanceFadeMode`: DISTANCE_FADE_DISABLED=0, DISTANCE_FADE_PIXEL_ALPHA=1, DISTANCE_FADE_PIXEL_DITHER=2, DISTANCE_FADE_OBJECT_DITHER=3
- `StencilMode`: STENCIL_MODE_DISABLED=0, STENCIL_MODE_OUTLINE=1, STENCIL_MODE_XRAY=2, STENCIL_MODE_CUSTOM=3
- `StencilFlags`: STENCIL_FLAG_READ=1, STENCIL_FLAG_WRITE=2, STENCIL_FLAG_WRITE_DEPTH_FAIL=4
- `StencilCompare`: STENCIL_COMPARE_ALWAYS=0, STENCIL_COMPARE_LESS=1, STENCIL_COMPARE_EQUAL=2, STENCIL_COMPARE_LESS_OR_EQUAL=3, STENCIL_COMPARE_GREATER=4, STENCIL_COMPARE_NOT_EQUAL=5, STENCIL_COMPARE_GREATER_OR_EQUAL=6

## `BlitMaterial` : `Material` `[instantiable]`

**Properties:**
- `blend_mode`: `int enum(Mix,Add,Subtract,Multiply,Disabled)` = `0`

**Enums:**
- `BlendMode`: BLEND_MODE_MIX=0, BLEND_MODE_ADD=1, BLEND_MODE_SUB=2, BLEND_MODE_MUL=3, BLEND_MODE_DISABLED=4, BLEND_MODE_PREMULTIPLIED_ALPHA=5

## `BoxMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(1, 1, 1)`
- `subdivide_width`: `int` = `0`
- `subdivide_height`: `int` = `0`
- `subdivide_depth`: `int` = `0`

## `BoxOccluder3D` : `Occluder3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(1, 1, 1)`

## `CameraAttributes` : `Resource` `[instantiable]`

**Properties:**
- `exposure_sensitivity`: `float`
- `exposure_multiplier`: `float`
- `auto_exposure_enabled`: `bool`
- `auto_exposure_scale`: `float`
- `auto_exposure_speed`: `float`

## `CameraAttributesPhysical` : `CameraAttributes` `[instantiable]`

**Properties:**
- `frustum_focus_distance`: `float` = `10.0`
- `frustum_focal_length`: `float` = `35.0`
- `frustum_near`: `float` = `0.05`
- `frustum_far`: `float` = `4000.0`
- `exposure_aperture`: `float` = `16.0`
- `exposure_shutter_speed`: `float` = `100.0`
- `auto_exposure_min_exposure_value`: `float` = `-8.0`
- `auto_exposure_max_exposure_value`: `float` = `10.0`

## `CameraAttributesPractical` : `CameraAttributes` `[instantiable]`

**Properties:**
- `dof_blur_far_enabled`: `bool` = `false`
- `dof_blur_far_distance`: `float` = `10.0`
- `dof_blur_far_transition`: `float` = `5.0`
- `dof_blur_near_enabled`: `bool` = `false`
- `dof_blur_near_distance`: `float` = `2.0`
- `dof_blur_near_transition`: `float` = `1.0`
- `dof_blur_amount`: `float` = `0.1`
- `auto_exposure_min_sensitivity`: `float` = `0.0`
- `auto_exposure_max_sensitivity`: `float` = `800.0`

## `CameraTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `camera_feed_id`: `int` = `0`
- `which_feed`: `int` = `0`
- `camera_is_active`: `bool` = `false`

## `CanvasItemMaterial` : `Material` `[instantiable]`

**Properties:**
- `blend_mode`: `int enum(Mix,Add,Subtract,Multiply,Premultiplied Alpha)` = `0`
- `light_mode`: `int enum(Normal,Unshaded,Light Only)` = `0`
- `particles_animation`: `bool` = `false`
- `particles_anim_h_frames`: `int`
- `particles_anim_v_frames`: `int`
- `particles_anim_loop`: `bool`

**Enums:**
- `BlendMode`: BLEND_MODE_MIX=0, BLEND_MODE_ADD=1, BLEND_MODE_SUB=2, BLEND_MODE_MUL=3, BLEND_MODE_PREMULT_ALPHA=4
- `LightMode`: LIGHT_MODE_NORMAL=0, LIGHT_MODE_UNSHADED=1, LIGHT_MODE_LIGHT_ONLY=2

## `CanvasTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `diffuse_texture`: `Texture2D`
- `normal_texture`: `Texture2D`
- `specular_texture`: `Texture2D`
- `specular_color`: `Color` = `Color(1, 1, 1, 1)`
- `specular_shininess`: `float` = `1.0`
- `texture_filter`: `int enum(Inherit,Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)` = `0`
- `texture_repeat`: `int enum(Inherit,Disabled,Enabled,Mirror)` = `0`

## `CapsuleMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `height`: `float` = `2.0`
- `radial_segments`: `int` = `64`
- `rings`: `int` = `8`

## `Compositor` : `Resource` `[instantiable]`

**Properties:**
- `compositor_effects`: `Array` = `[]`

## `CompositorEffect` : `Resource` `[instantiable]`

**Properties:**
- `enabled`: `bool`
- `effect_callback_type`: `int enum(Pre Opaque,Post Opaque,Post Sky,Pre Transparent,Post Transparent)`
- `access_resolved_color`: `bool`
- `access_resolved_depth`: `bool`
- `needs_motion_vectors`: `bool`
- `needs_normal_roughness`: `bool`
- `needs_separate_specular`: `bool`

**Enums:**
- `EffectCallbackType`: EFFECT_CALLBACK_TYPE_PRE_OPAQUE=0, EFFECT_CALLBACK_TYPE_POST_OPAQUE=1, EFFECT_CALLBACK_TYPE_POST_SKY=2, EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT=3, EFFECT_CALLBACK_TYPE_POST_TRANSPARENT=4, EFFECT_CALLBACK_TYPE_MAX=5

## `CompressedCubemap` : `CompressedTextureLayered` `[instantiable]`

## `CompressedCubemapArray` : `CompressedTextureLayered` `[instantiable]`

## `CompressedTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `load_path`: `String` = `""`

## `CompressedTexture2DArray` : `CompressedTextureLayered` `[instantiable]`

## `CompressedTexture3D` : `Texture3D` `[instantiable]`

**Properties:**
- `load_path`: `String` = `""`

## `CompressedTextureLayered` : `TextureLayered` `[abstract/singleton]`

**Properties:**
- `load_path`: `String`

## `Cubemap` : `ImageTextureLayered` `[instantiable]`

## `CubemapArray` : `ImageTextureLayered` `[instantiable]`

## `CurveTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `width`: `int` = `256`
- `texture_mode`: `int enum(RGB,Red)` = `0`
- `curve`: `Curve`

**Enums:**
- `TextureMode`: TEXTURE_MODE_RGB=0, TEXTURE_MODE_RED=1

## `CurveXYZTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `width`: `int` = `256`
- `curve_x`: `Curve`
- `curve_y`: `Curve`
- `curve_z`: `Curve`

## `CylinderMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `top_radius`: `float` = `0.5`
- `bottom_radius`: `float` = `0.5`
- `height`: `float` = `2.0`
- `radial_segments`: `int` = `64`
- `rings`: `int` = `4`
- `cap_top`: `bool` = `true`
- `cap_bottom`: `bool` = `true`

## `DPITexture` : `Texture2D` `[instantiable]`

**Properties:**
- `fix_alpha_border`: `bool` = `false`
- `premult_alpha`: `bool` = `false`
- `base_scale`: `float` = `1.0`
- `saturation`: `float` = `1.0`
- `color_map`: `Dictionary` = `{}`

## `DrawableTexture2D` : `Texture2D` `[instantiable]`

**Enums:**
- `DrawableFormat`: DRAWABLE_FORMAT_RGBA8=0, DRAWABLE_FORMAT_RGBA8_SRGB=1, DRAWABLE_FORMAT_RGBAH=2, DRAWABLE_FORMAT_RGBAF=3

## `Environment` : `Resource` `[instantiable]`

**Properties:**
- `background_mode`: `int enum(Clear Color,Custom Color,Sky,Canvas,Keep,Camera Feed)` = `0`
- `background_color`: `Color` = `Color(0, 0, 0, 1)`
- `background_energy_multiplier`: `float` = `1.0`
- `background_intensity`: `float` = `30000.0`
- `background_canvas_max_layer`: `int` = `0`
- `background_camera_feed_id`: `int` = `1`
- `sky`: `Sky`
- `sky_custom_fov`: `float` = `0.0`
- `sky_rotation`: `Vector3` = `Vector3(0, 0, 0)`
- `ambient_light_source`: `int enum(Background,Disabled,Color,Sky)` = `0`
- `ambient_light_color`: `Color` = `Color(0, 0, 0, 1)`
- `ambient_light_sky_contribution`: `float` = `1.0`
- `ambient_light_energy`: `float` = `1.0`
- `reflected_light_source`: `int enum(Background,Disabled,Sky)` = `0`
- `tonemap_mode`: `int enum(Linear,Reinhard,Filmic,ACES,AgX)` = `0`
- `tonemap_exposure`: `float` = `1.0`
- `tonemap_white`: `float` = `1.0`
- `tonemap_agx_white`: `float` = `16.29`
- `tonemap_agx_contrast`: `float` = `1.25`
- `ssr_enabled`: `bool` = `false`
- `ssr_max_steps`: `int` = `64`
- `ssr_fade_in`: `float` = `0.15`
- `ssr_fade_out`: `float` = `2.0`
- `ssr_depth_tolerance`: `float` = `0.5`
- `ssao_enabled`: `bool` = `false`
- `ssao_radius`: `float` = `1.0`
- `ssao_intensity`: `float` = `2.0`
- `ssao_power`: `float` = `1.5`
- `ssao_detail`: `float` = `0.5`
- `ssao_horizon`: `float` = `0.06`
- `ssao_sharpness`: `float` = `0.98`
- `ssao_light_affect`: `float` = `0.0`
- `ssao_ao_channel_affect`: `float` = `0.0`
- `ssil_enabled`: `bool` = `false`
- `ssil_radius`: `float` = `5.0`
- `ssil_intensity`: `float` = `1.0`
- `ssil_sharpness`: `float` = `0.98`
- `ssil_normal_rejection`: `float` = `1.0`
- `sdfgi_enabled`: `bool` = `false`
- `sdfgi_use_occlusion`: `bool` = `false`
- `sdfgi_read_sky_light`: `bool` = `true`
- `sdfgi_bounce_feedback`: `float` = `0.5`
- `sdfgi_cascades`: `int` = `4`
- `sdfgi_min_cell_size`: `float` = `0.2`
- `sdfgi_cascade0_distance`: `float` = `12.8`
- `sdfgi_max_distance`: `float` = `204.8`
- `sdfgi_y_scale`: `int enum(50% (Compact),75% (Balanced),100% (Sparse))` = `1`
- `sdfgi_energy`: `float` = `1.0`
- `sdfgi_normal_bias`: `float` = `1.1`
- `sdfgi_probe_bias`: `float` = `1.1`
- `glow_enabled`: `bool` = `false`
- `glow_levels/1`: `float` = `0.0`
- `glow_levels/2`: `float` = `0.8`
- `glow_levels/3`: `float` = `0.4`
- `glow_levels/4`: `float` = `0.1`
- `glow_levels/5`: `float` = `0.0`
- `glow_levels/6`: `float` = `0.0`
- `glow_levels/7`: `float` = `0.0`
- `glow_normalized`: `bool` = `false`
- `glow_intensity`: `float` = `0.3`
- `glow_strength`: `float` = `1.0`
- `glow_mix`: `float` = `0.05`
- `glow_bloom`: `float` = `0.0`
- `glow_blend_mode`: `int enum(Additive,Screen,Soft Light,Replace,Mix)` = `1`
- `glow_hdr_threshold`: `float` = `1.0`
- `glow_hdr_scale`: `float` = `2.0`
- `glow_hdr_luminance_cap`: `float` = `12.0`
- `glow_map_strength`: `float` = `0.8`
- `glow_map`: `Texture2D`
- `fog_enabled`: `bool` = `false`
- `fog_mode`: `int enum(Exponential,Depth)` = `0`
- `fog_light_color`: `Color` = `Color(0.518, 0.553, 0.608, 1)`
- `fog_light_energy`: `float` = `1.0`
- `fog_sun_scatter`: `float` = `0.0`
- `fog_density`: `float` = `0.01`
- `fog_aerial_perspective`: `float` = `0.0`
- `fog_sky_affect`: `float` = `1.0`
- `fog_height`: `float` = `0.0`
- `fog_height_density`: `float` = `0.0`
- `fog_depth_curve`: `float` = `1.0`
- `fog_depth_begin`: `float` = `10.0`
- `fog_depth_end`: `float` = `100.0`
- `volumetric_fog_enabled`: `bool` = `false`
- `volumetric_fog_density`: `float` = `0.05`
- `volumetric_fog_albedo`: `Color` = `Color(1, 1, 1, 1)`
- `volumetric_fog_emission`: `Color` = `Color(0, 0, 0, 1)`
- `volumetric_fog_emission_energy`: `float` = `1.0`
- `volumetric_fog_gi_inject`: `float` = `1.0`
- `volumetric_fog_anisotropy`: `float` = `0.2`
- `volumetric_fog_length`: `float` = `64.0`
- `volumetric_fog_detail_spread`: `float` = `2.0`
- `volumetric_fog_ambient_inject`: `float` = `0.0`
- `volumetric_fog_sky_affect`: `float` = `1.0`
- `volumetric_fog_temporal_reprojection_enabled`: `bool` = `true`
- `volumetric_fog_temporal_reprojection_amount`: `float` = `0.9`
- `adjustment_enabled`: `bool` = `false`
- `adjustment_brightness`: `float` = `1.0`
- `adjustment_contrast`: `float` = `1.0`
- `adjustment_saturation`: `float` = `1.0`
- `adjustment_color_correction`: `Texture2D,Texture3D`

**Enums:**
- `BGMode`: BG_CLEAR_COLOR=0, BG_COLOR=1, BG_SKY=2, BG_CANVAS=3, BG_KEEP=4, BG_CAMERA_FEED=5, BG_MAX=6
- `AmbientSource`: AMBIENT_SOURCE_BG=0, AMBIENT_SOURCE_DISABLED=1, AMBIENT_SOURCE_COLOR=2, AMBIENT_SOURCE_SKY=3
- `ReflectionSource`: REFLECTION_SOURCE_BG=0, REFLECTION_SOURCE_DISABLED=1, REFLECTION_SOURCE_SKY=2
- `ToneMapper`: TONE_MAPPER_LINEAR=0, TONE_MAPPER_REINHARDT=1, TONE_MAPPER_FILMIC=2, TONE_MAPPER_ACES=3, TONE_MAPPER_AGX=4
- `GlowBlendMode`: GLOW_BLEND_MODE_ADDITIVE=0, GLOW_BLEND_MODE_SCREEN=1, GLOW_BLEND_MODE_SOFTLIGHT=2, GLOW_BLEND_MODE_REPLACE=3, GLOW_BLEND_MODE_MIX=4
- `FogMode`: FOG_MODE_EXPONENTIAL=0, FOG_MODE_DEPTH=1
- `SDFGIYScale`: SDFGI_Y_SCALE_50_PERCENT=0, SDFGI_Y_SCALE_75_PERCENT=1, SDFGI_Y_SCALE_100_PERCENT=2

## `ExternalTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `size`: `Vector2` = `Vector2(256, 256)`

## `FogMaterial` : `Material` `[instantiable]`

**Properties:**
- `density`: `float` = `1.0`
- `albedo`: `Color` = `Color(1, 1, 1, 1)`
- `emission`: `Color` = `Color(0, 0, 0, 1)`
- `height_falloff`: `float` = `0.0`
- `edge_fade`: `float` = `0.1`
- `density_texture`: `Texture3D`

## `GradientTexture1D` : `Texture2D` `[instantiable]`

**Properties:**
- `gradient`: `Gradient`
- `width`: `int` = `256`
- `use_hdr`: `bool` = `false`

## `GradientTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `gradient`: `Gradient`
- `width`: `int` = `64`
- `height`: `int` = `64`
- `use_hdr`: `bool` = `false`
- `fill`: `int enum(Linear,Radial,Square,Conic)` = `0`
- `fill_from`: `Vector2` = `Vector2(0, 0)`
- `fill_to`: `Vector2` = `Vector2(1, 0)`
- `repeat`: `int enum(No Repeat,Repeat,Mirror Repeat)` = `0`

**Enums:**
- `Fill`: FILL_LINEAR=0, FILL_RADIAL=1, FILL_SQUARE=2, FILL_CONIC=3
- `Repeat`: REPEAT_NONE=0, REPEAT=1, REPEAT_MIRROR=2

## `Image` : `Resource` `[instantiable]`

**Properties:**
- `data`: `Dictionary`

**Enums:**
- `Format`: FORMAT_L8=0, FORMAT_LA8=1, FORMAT_R8=2, FORMAT_RG8=3, FORMAT_RGB8=4, FORMAT_RGBA8=5, FORMAT_RGBA4444=6, FORMAT_RGB565=7, FORMAT_RF=8, FORMAT_RGF=9, FORMAT_RGBF=10, FORMAT_RGBAF=11, FORMAT_RH=12, FORMAT_RGH=13, FORMAT_RGBH=14, FORMAT_RGBAH=15, FORMAT_RGBE9995=16, FORMAT_DXT1=17, FORMAT_DXT3=18, FORMAT_DXT5=19, FORMAT_RGTC_R=20, FORMAT_RGTC_RG=21, FORMAT_BPTC_RGBA=22, FORMAT_BPTC_RGBF=23, FORMAT_BPTC_RGBFU=24, FORMAT_ETC=25, FORMAT_ETC2_R11=26, FORMAT_ETC2_R11S=27, FORMAT_ETC2_RG11=28, FORMAT_ETC2_RG11S=29, FORMAT_ETC2_RGB8=30, FORMAT_ETC2_RGBA8=31, FORMAT_ETC2_RGB8A1=32, FORMAT_ETC2_RA_AS_RG=33, FORMAT_DXT5_RA_AS_RG=34, FORMAT_ASTC_4x4=35, FORMAT_ASTC_4x4_HDR=36, FORMAT_ASTC_8x8=37, FORMAT_ASTC_8x8_HDR=38, FORMAT_R16=39, FORMAT_RG16=40, FORMAT_RGB16=41, FORMAT_RGBA16=42, FORMAT_R16I=43, FORMAT_RG16I=44, FORMAT_RGB16I=45, FORMAT_RGBA16I=46, FORMAT_ASTC_6x6=47, FORMAT_ASTC_6x6_HDR=48, FORMAT_MAX=49
- `Interpolation`: INTERPOLATE_NEAREST=0, INTERPOLATE_BILINEAR=1, INTERPOLATE_CUBIC=2, INTERPOLATE_TRILINEAR=3, INTERPOLATE_LANCZOS=4
- `AlphaMode`: ALPHA_NONE=0, ALPHA_BIT=1, ALPHA_BLEND=2
- `CompressMode`: COMPRESS_S3TC=0, COMPRESS_ETC=1, COMPRESS_ETC2=2, COMPRESS_BPTC=3, COMPRESS_ASTC=4, COMPRESS_MAX=5
- `UsedChannels`: USED_CHANNELS_L=0, USED_CHANNELS_LA=1, USED_CHANNELS_R=2, USED_CHANNELS_RG=3, USED_CHANNELS_RGB=4, USED_CHANNELS_RGBA=5
- `CompressSource`: COMPRESS_SOURCE_GENERIC=0, COMPRESS_SOURCE_SRGB=1, COMPRESS_SOURCE_NORMAL=2
- `CompressProfile`: COMPRESS_PROFILE_AUTOMATIC=0, COMPRESS_PROFILE_MAX_QUALITY=1, COMPRESS_PROFILE_COMPRESSED=2, COMPRESS_PROFILE_MAX_COMPRESSION=3, COMPRESS_PROFILE_MAX=4
- `ASTCFormat`: ASTC_FORMAT_4x4=0, ASTC_FORMAT_8x8=1

## `ImageTexture` : `Texture2D` `[instantiable]`

## `ImageTexture3D` : `Texture3D` `[instantiable]`

## `ImageTextureLayered` : `TextureLayered` `[abstract/singleton]`

## `ImmediateMesh` : `Mesh` `[instantiable]`

## `LightmapGIData` : `Resource` `[instantiable]`

**Properties:**
- `lightmap_textures`: `Array` = `[]`
- `shadowmask_textures`: `Array` = `[]`

**Enums:**
- `ShadowmaskMode`: SHADOWMASK_MODE_NONE=0, SHADOWMASK_MODE_REPLACE=1, SHADOWMASK_MODE_OVERLAY=2

## `Lightmapper` : `RefCounted` `[abstract/singleton]`

## `LightmapperRD` : `Lightmapper` `[instantiable]`

## `Material` : `Resource` `[instantiable]`

**Properties:**
- `render_priority`: `int`
- `next_pass`: `Material`

## `Mesh` : `Resource` `[instantiable]`

**Properties:**
- `lightmap_size_hint`: `Vector2i`

**Enums:**
- `PrimitiveType`: PRIMITIVE_POINTS=0, PRIMITIVE_LINES=1, PRIMITIVE_LINE_STRIP=2, PRIMITIVE_TRIANGLES=3, PRIMITIVE_TRIANGLE_STRIP=4
- `ArrayType`: ARRAY_VERTEX=0, ARRAY_NORMAL=1, ARRAY_TANGENT=2, ARRAY_COLOR=3, ARRAY_TEX_UV=4, ARRAY_TEX_UV2=5, ARRAY_CUSTOM0=6, ARRAY_CUSTOM1=7, ARRAY_CUSTOM2=8, ARRAY_CUSTOM3=9, ARRAY_BONES=10, ARRAY_WEIGHTS=11, ARRAY_INDEX=12, ARRAY_MAX=13
- `ArrayCustomFormat`: ARRAY_CUSTOM_RGBA8_UNORM=0, ARRAY_CUSTOM_RGBA8_SNORM=1, ARRAY_CUSTOM_RG_HALF=2, ARRAY_CUSTOM_RGBA_HALF=3, ARRAY_CUSTOM_R_FLOAT=4, ARRAY_CUSTOM_RG_FLOAT=5, ARRAY_CUSTOM_RGB_FLOAT=6, ARRAY_CUSTOM_RGBA_FLOAT=7, ARRAY_CUSTOM_MAX=8
- `ArrayFormat`: ARRAY_FORMAT_VERTEX=1, ARRAY_FORMAT_NORMAL=2, ARRAY_FORMAT_TANGENT=4, ARRAY_FORMAT_COLOR=8, ARRAY_FORMAT_TEX_UV=16, ARRAY_FORMAT_TEX_UV2=32, ARRAY_FORMAT_CUSTOM0=64, ARRAY_FORMAT_CUSTOM1=128, ARRAY_FORMAT_CUSTOM2=256, ARRAY_FORMAT_CUSTOM3=512, ARRAY_FORMAT_BONES=1024, ARRAY_FORMAT_WEIGHTS=2048, ARRAY_FORMAT_INDEX=4096, ARRAY_FORMAT_BLEND_SHAPE_MASK=7, ARRAY_FORMAT_CUSTOM_BASE=13, ARRAY_FORMAT_CUSTOM_BITS=3, ARRAY_FORMAT_CUSTOM0_SHIFT=13, ARRAY_FORMAT_CUSTOM1_SHIFT=16, ARRAY_FORMAT_CUSTOM2_SHIFT=19, ARRAY_FORMAT_CUSTOM3_SHIFT=22, ARRAY_FORMAT_CUSTOM_MASK=7, ARRAY_COMPRESS_FLAGS_BASE=25, ARRAY_FLAG_USE_2D_VERTICES=33554432, ARRAY_FLAG_USE_DYNAMIC_UPDATE=67108864, ARRAY_FLAG_USE_8_BONE_WEIGHTS=134217728, ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY=268435456, ARRAY_FLAG_COMPRESS_ATTRIBUTES=536870912, ARRAY_FLAG_USE_STORAGE_BUFFER=1073741824
- `BlendShapeMode`: BLEND_SHAPE_MODE_NORMALIZED=0, BLEND_SHAPE_MODE_RELATIVE=1

## `MeshDataTool` : `RefCounted` `[instantiable]`

## `MeshTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `mesh`: `Mesh`
- `base_texture`: `Texture2D`
- `image_size`: `Vector2` = `Vector2(0, 0)`

## `MultiMesh` : `Resource` `[instantiable]`

**Properties:**
- `transform_format`: `int enum(2D,3D)` = `0`
- `use_colors`: `bool` = `false`
- `use_custom_data`: `bool` = `false`
- `custom_aabb`: `AABB` = `AABB(0, 0, 0, 0, 0, 0)`
- `instance_count`: `int` = `0`
- `visible_instance_count`: `int` = `-1`
- `mesh`: `BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,QuadMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `buffer`: `PackedFloat32Array` = `PackedFloat32Array()`
- `physics_interpolation_quality`: `int enum(Fast,High)` = `0`

**Enums:**
- `TransformFormat`: TRANSFORM_2D=0, TRANSFORM_3D=1
- `PhysicsInterpolationQuality`: INTERP_QUALITY_FAST=0, INTERP_QUALITY_HIGH=1

## `NoiseTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `width`: `int` = `512`
- `height`: `int` = `512`
- `generate_mipmaps`: `bool` = `true`
- `noise`: `FastNoiseLite,Noise`
- `color_ramp`: `Gradient`
- `seamless`: `bool` = `false`
- `invert`: `bool` = `false`
- `in_3d_space`: `bool` = `false`
- `as_normal_map`: `bool` = `false`
- `normalize`: `bool` = `true`
- `seamless_blend_skirt`: `float` = `0.1`
- `bump_strength`: `float` = `8.0`

## `NoiseTexture3D` : `Texture3D` `[instantiable]`

**Properties:**
- `width`: `int` = `64`
- `height`: `int` = `64`
- `depth`: `int` = `64`
- `noise`: `FastNoiseLite,Noise`
- `color_ramp`: `Gradient`
- `seamless`: `bool` = `false`
- `invert`: `bool` = `false`
- `normalize`: `bool` = `true`
- `seamless_blend_skirt`: `float` = `0.1`

## `ORMMaterial3D` : `BaseMaterial3D` `[instantiable]`

## `Occluder3D` : `Resource` `[abstract/singleton]`

## `OccluderPolygon2D` : `Resource` `[instantiable]`

**Properties:**
- `closed`: `bool` = `true`
- `cull_mode`: `int enum(Disabled,ClockWise,CounterClockWise)` = `0`
- `polygon`: `PackedVector2Array` = `PackedVector2Array()`

**Enums:**
- `CullMode`: CULL_DISABLED=0, CULL_CLOCKWISE=1, CULL_COUNTER_CLOCKWISE=2

## `PanoramaSkyMaterial` : `Material` `[instantiable]`

**Properties:**
- `panorama`: `Texture2D`
- `filter`: `bool` = `true`
- `energy_multiplier`: `float` = `1.0`

## `ParticleProcessMaterial` : `Material` `[instantiable]`

**Properties:**
- `lifetime_randomness`: `float` = `0.0`
- `particle_flag_align_y`: `bool` = `false`
- `particle_flag_rotate_y`: `bool` = `false`
- `particle_flag_disable_z`: `bool` = `false`
- `particle_flag_damping_as_friction`: `bool` = `false`
- `particle_flag_inherit_emitter_scale`: `bool` = `false`
- `particle_flag_preserve_color`: `bool` = `false`
- `emission_shape_offset`: `Vector3` = `Vector3(0, 0, 0)`
- `emission_shape_scale`: `Vector3` = `Vector3(1, 1, 1)`
- `emission_shape`: `int enum(Point,Sphere,Sphere Surface,Box,Points,Directed Points,Ring)` = `0`
- `emission_sphere_radius`: `float`
- `emission_box_extents`: `Vector3`
- `emission_point_texture`: `Texture2D`
- `emission_normal_texture`: `Texture2D`
- `emission_color_texture`: `Texture2D`
- `emission_point_count`: `int`
- `emission_ring_axis`: `Vector3`
- `emission_ring_height`: `float`
- `emission_ring_radius`: `float`
- `emission_ring_inner_radius`: `float`
- `emission_ring_cone_angle`: `float`
- `angle_min`: `float` = `0.0`
- `angle_max`: `float` = `0.0`
- `angle_curve`: `CurveTexture`
- `use_rotation_3d`: `bool` = `false`
- `rotation_3d_min`: `Vector3` = `Vector3(0, 0, 0)`
- `rotation_3d_max`: `Vector3` = `Vector3(0, 0, 0)`
- `inherit_velocity_ratio`: `float` = `0.0`
- `velocity_pivot`: `Vector3` = `Vector3(0, 0, 0)`
- `direction`: `Vector3` = `Vector3(1, 0, 0)`
- `spread`: `float` = `45.0`
- `flatness`: `float` = `0.0`
- `initial_velocity_min`: `float` = `0.0`
- `initial_velocity_max`: `float` = `0.0`
- `angular_velocity_min`: `float` = `0.0`
- `angular_velocity_max`: `float` = `0.0`
- `angular_velocity_curve`: `CurveTexture`
- `directional_velocity_min`: `float`
- `directional_velocity_max`: `float`
- `directional_velocity_curve`: `CurveXYZTexture`
- `orbit_velocity_min`: `float` = `0.0`
- `orbit_velocity_max`: `float` = `0.0`
- `orbit_velocity_curve`: `CurveTexture,CurveXYZTexture`
- `radial_velocity_min`: `float` = `0.0`
- `radial_velocity_max`: `float` = `0.0`
- `radial_velocity_curve`: `CurveTexture`
- `velocity_limit_curve`: `CurveTexture`
- `use_rotation_velocity_3d`: `bool` = `false`
- `rotation_velocity_3d_min`: `Vector3`
- `rotation_velocity_3d_max`: `Vector3`
- `rotation_velocity_3d_curve`: `CurveXYZTexture`
- `gravity`: `Vector3` = `Vector3(0, -9.8, 0)`
- `linear_accel_min`: `float` = `0.0`
- `linear_accel_max`: `float` = `0.0`
- `linear_accel_curve`: `CurveTexture`
- `radial_accel_min`: `float` = `0.0`
- `radial_accel_max`: `float` = `0.0`
- `radial_accel_curve`: `CurveTexture`
- `tangential_accel_min`: `float` = `0.0`
- `tangential_accel_max`: `float` = `0.0`
- `tangential_accel_curve`: `CurveTexture`
- `damping_min`: `float` = `0.0`
- `damping_max`: `float` = `0.0`
- `damping_curve`: `CurveTexture`
- `attractor_interaction_enabled`: `bool` = `true`
- `use_scale_3d`: `bool` = `false`
- `scale_3d_min`: `Vector3` = `Vector3(1, 1, 1)`
- `scale_3d_max`: `Vector3` = `Vector3(1, 1, 1)`
- `scale_min`: `float` = `1.0`
- `scale_max`: `float` = `1.0`
- `scale_curve`: `CurveTexture,CurveXYZTexture`
- `scale_over_velocity_min`: `float` = `0.0`
- `scale_over_velocity_max`: `float` = `0.0`
- `scale_over_velocity_curve`: `CurveTexture,CurveXYZTexture`
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `color_ramp`: `GradientTexture1D`
- `color_initial_ramp`: `GradientTexture1D`
- `alpha_curve`: `CurveTexture`
- `emission_curve`: `CurveTexture`
- `hue_variation_min`: `float` = `0.0`
- `hue_variation_max`: `float` = `0.0`
- `hue_variation_curve`: `CurveTexture`
- `anim_speed_min`: `float` = `0.0`
- `anim_speed_max`: `float` = `0.0`
- `anim_speed_curve`: `CurveTexture`
- `anim_offset_min`: `float` = `0.0`
- `anim_offset_max`: `float` = `0.0`
- `anim_offset_curve`: `CurveTexture`
- `turbulence_enabled`: `bool` = `false`
- `turbulence_noise_strength`: `float` = `1.0`
- `turbulence_noise_scale`: `float` = `9.0`
- `turbulence_noise_speed`: `Vector3` = `Vector3(0, 0, 0)`
- `turbulence_noise_speed_random`: `float` = `0.2`
- `turbulence_influence_min`: `float` = `0.1`
- `turbulence_influence_max`: `float` = `0.1`
- `turbulence_initial_displacement_min`: `float` = `0.0`
- `turbulence_initial_displacement_max`: `float` = `0.0`
- `turbulence_influence_over_life`: `CurveTexture`
- `collision_mode`: `int enum(Disabled,Rigid,Hide On Contact)` = `0`
- `collision_friction`: `float`
- `collision_bounce`: `float`
- `collision_use_scale`: `bool` = `false`
- `sub_emitter_mode`: `int enum(Disabled:0,Constant:1,At Start:4,At End:2,At Collision:3)` = `0`
- `sub_emitter_frequency`: `float`
- `sub_emitter_amount_at_end`: `int`
- `sub_emitter_amount_at_collision`: `int`
- `sub_emitter_amount_at_start`: `int`
- `sub_emitter_keep_velocity`: `bool` = `false`

**Enums:**
- `Parameter`: PARAM_INITIAL_LINEAR_VELOCITY=0, PARAM_ANGULAR_VELOCITY=1, PARAM_ORBIT_VELOCITY=2, PARAM_LINEAR_ACCEL=3, PARAM_RADIAL_ACCEL=4, PARAM_TANGENTIAL_ACCEL=5, PARAM_DAMPING=6, PARAM_ANGLE=7, PARAM_SCALE=8, PARAM_HUE_VARIATION=9, PARAM_ANIM_SPEED=10, PARAM_ANIM_OFFSET=11, PARAM_RADIAL_VELOCITY=15, PARAM_DIRECTIONAL_VELOCITY=16, PARAM_SCALE_OVER_VELOCITY=17, PARAM_MAX=18, PARAM_TURB_VEL_INFLUENCE=13, PARAM_TURB_INIT_DISPLACEMENT=14, PARAM_TURB_INFLUENCE_OVER_LIFE=12
- `ParticleFlags`: PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY=0, PARTICLE_FLAG_ROTATE_Y=1, PARTICLE_FLAG_DISABLE_Z=2, PARTICLE_FLAG_DAMPING_AS_FRICTION=3, PARTICLE_FLAG_INHERIT_EMITTER_SCALE=4, PARTICLE_FLAG_PRESERVE_COLOR=5, PARTICLE_FLAG_MAX=6
- `EmissionShape`: EMISSION_SHAPE_POINT=0, EMISSION_SHAPE_SPHERE=1, EMISSION_SHAPE_SPHERE_SURFACE=2, EMISSION_SHAPE_BOX=3, EMISSION_SHAPE_POINTS=4, EMISSION_SHAPE_DIRECTED_POINTS=5, EMISSION_SHAPE_RING=6, EMISSION_SHAPE_MAX=7
- `SubEmitterMode`: SUB_EMITTER_DISABLED=0, SUB_EMITTER_CONSTANT=1, SUB_EMITTER_AT_END=2, SUB_EMITTER_AT_COLLISION=3, SUB_EMITTER_AT_START=4, SUB_EMITTER_MAX=5
- `CollisionMode`: COLLISION_DISABLED=0, COLLISION_RIGID=1, COLLISION_HIDE_ON_CONTACT=2, COLLISION_MAX=3

**Signals:** `emission_shape_changed()`

## `PhysicalSkyMaterial` : `Material` `[instantiable]`

**Properties:**
- `rayleigh_coefficient`: `float` = `2.0`
- `rayleigh_color`: `Color` = `Color(0.3, 0.405, 0.6, 1)`
- `mie_coefficient`: `float` = `0.005`
- `mie_eccentricity`: `float` = `0.8`
- `mie_color`: `Color` = `Color(0.69, 0.729, 0.812, 1)`
- `turbidity`: `float` = `10.0`
- `sun_disk_scale`: `float` = `1.0`
- `ground_color`: `Color` = `Color(0.1, 0.07, 0.034, 1)`
- `energy_multiplier`: `float` = `1.0`
- `use_debanding`: `bool` = `true`
- `night_sky`: `Texture2D`

## `PlaceholderCubemap` : `PlaceholderTextureLayered` `[instantiable]`

## `PlaceholderCubemapArray` : `PlaceholderTextureLayered` `[instantiable]`

## `PlaceholderMaterial` : `Material` `[instantiable]`

## `PlaceholderMesh` : `Mesh` `[instantiable]`

**Properties:**
- `aabb`: `AABB` = `AABB(0, 0, 0, 0, 0, 0)`

## `PlaceholderTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `size`: `Vector2` = `Vector2(1, 1)`

## `PlaceholderTexture2DArray` : `PlaceholderTextureLayered` `[instantiable]`

## `PlaceholderTexture3D` : `Texture3D` `[instantiable]`

**Properties:**
- `size`: `Vector3i` = `Vector3i(1, 1, 1)`

## `PlaceholderTextureLayered` : `TextureLayered` `[abstract/singleton]`

**Properties:**
- `size`: `Vector2i`
- `layers`: `int`

## `PlaneMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `size`: `Vector2` = `Vector2(2, 2)`
- `subdivide_width`: `int` = `0`
- `subdivide_depth`: `int` = `0`
- `center_offset`: `Vector3` = `Vector3(0, 0, 0)`
- `orientation`: `int enum(Face X,Face Y,Face Z)` = `1`

**Enums:**
- `Orientation`: FACE_X=0, FACE_Y=1, FACE_Z=2

## `PointMesh` : `PrimitiveMesh` `[instantiable]`

## `PolygonOccluder3D` : `Occluder3D` `[instantiable]`

**Properties:**
- `polygon`: `PackedVector2Array` = `PackedVector2Array()`

## `PortableCompressedTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `size_override`: `Vector2` = `Vector2(0, 0)`
- `keep_compressed_buffer`: `bool` = `false`

**Enums:**
- `CompressionMode`: COMPRESSION_MODE_LOSSLESS=0, COMPRESSION_MODE_LOSSY=1, COMPRESSION_MODE_BASIS_UNIVERSAL=2, COMPRESSION_MODE_S3TC=3, COMPRESSION_MODE_ETC2=4, COMPRESSION_MODE_BPTC=5, COMPRESSION_MODE_ASTC=6

## `PrimitiveMesh` : `Mesh` `[instantiable]`

**Properties:**
- `material`: `BaseMaterial3D,ShaderMaterial`
- `custom_aabb`: `AABB`
- `flip_faces`: `bool`
- `add_uv2`: `bool`
- `uv2_padding`: `float`

## `PrismMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `left_to_right`: `float` = `0.5`
- `size`: `Vector3` = `Vector3(1, 1, 1)`
- `subdivide_width`: `int` = `0`
- `subdivide_height`: `int` = `0`
- `subdivide_depth`: `int` = `0`

## `ProceduralSkyMaterial` : `Material` `[instantiable]`

**Properties:**
- `sky_top_color`: `Color` = `Color(0.385, 0.454, 0.55, 1)`
- `sky_horizon_color`: `Color` = `Color(0.6463, 0.6558, 0.6708, 1)`
- `sky_curve`: `float` = `0.15`
- `sky_energy_multiplier`: `float` = `1.0`
- `sky_cover`: `Texture2D`
- `sky_cover_modulate`: `Color` = `Color(1, 1, 1, 1)`
- `ground_bottom_color`: `Color` = `Color(0.2, 0.169, 0.133, 1)`
- `ground_horizon_color`: `Color` = `Color(0.6463, 0.6558, 0.6708, 1)`
- `ground_curve`: `float` = `0.02`
- `ground_energy_multiplier`: `float` = `1.0`
- `sun_angle_max`: `float` = `30.0`
- `sun_curve`: `float` = `0.15`
- `use_debanding`: `bool` = `true`
- `energy_multiplier`: `float` = `1.0`

## `QuadMesh` : `PlaneMesh` `[instantiable]`

## `QuadOccluder3D` : `Occluder3D` `[instantiable]`

**Properties:**
- `size`: `Vector2` = `Vector2(1, 1)`

## `RibbonTrailMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `shape`: `int enum(Flat,Cross)` = `1`
- `size`: `float` = `1.0`
- `sections`: `int` = `5`
- `section_length`: `float` = `0.2`
- `section_segments`: `int` = `3`
- `curve`: `Curve`

**Enums:**
- `Shape`: SHAPE_FLAT=0, SHAPE_CROSS=1

## `Shader` : `Resource` `[instantiable]`

**Properties:**
- `code`: `String` = `""`

**Enums:**
- `Mode`: MODE_SPATIAL=0, MODE_CANVAS_ITEM=1, MODE_PARTICLES=2, MODE_SKY=3, MODE_FOG=4, MODE_TEXTURE_BLIT=5

## `ShaderMaterial` : `Material` `[instantiable]`

**Properties:**
- `shader`: `Shader`

## `Sky` : `Resource` `[instantiable]`

**Properties:**
- `sky_material`: `PanoramaSkyMaterial,ProceduralSkyMaterial,PhysicalSkyMaterial,ShaderMaterial`
- `process_mode`: `int enum(Automatic,High-Quality,High-Quality Incremental,Real-Time)` = `0`
- `radiance_size`: `int enum(32,64,128,256,512,1024,2048)` = `3`

**Enums:**
- `RadianceSize`: RADIANCE_SIZE_32=0, RADIANCE_SIZE_64=1, RADIANCE_SIZE_128=2, RADIANCE_SIZE_256=3, RADIANCE_SIZE_512=4, RADIANCE_SIZE_1024=5, RADIANCE_SIZE_2048=6, RADIANCE_SIZE_MAX=7
- `ProcessMode`: PROCESS_MODE_AUTOMATIC=0, PROCESS_MODE_QUALITY=1, PROCESS_MODE_INCREMENTAL=2, PROCESS_MODE_REALTIME=3

## `SphereMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `height`: `float` = `1.0`
- `radial_segments`: `int` = `64`
- `rings`: `int` = `32`
- `is_hemisphere`: `bool` = `false`

## `SphereOccluder3D` : `Occluder3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `1.0`

## `StandardMaterial3D` : `BaseMaterial3D` `[instantiable]`

## `StreamedTexture2D` : `Texture2D` `[instantiable]`

**Properties:**
- `load_path`: `String` = `""`
- `max_lod_override`: `int enum(Setting Default,0,1,2,3,4,5,6,7,8,9,10,11,12,13)` = `0`
- `min_lod_override`: `int enum(Setting Default,0,1,2,3,4,5,6,7,8,9,10,11,12,13)` = `0`

## `SurfaceTool` : `RefCounted` `[instantiable]`

**Enums:**
- `CustomFormat`: CUSTOM_RGBA8_UNORM=0, CUSTOM_RGBA8_SNORM=1, CUSTOM_RG_HALF=2, CUSTOM_RGBA_HALF=3, CUSTOM_R_FLOAT=4, CUSTOM_RG_FLOAT=5, CUSTOM_RGB_FLOAT=6, CUSTOM_RGBA_FLOAT=7, CUSTOM_MAX=8
- `SkinWeightCount`: SKIN_4_WEIGHTS=0, SKIN_8_WEIGHTS=1

## `TextMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `font`: `Font`
- `font_size`: `int` = `16`
- `horizontal_alignment`: `int enum(Left,Center,Right,Fill)` = `1`
- `vertical_alignment`: `int enum(Top,Center,Bottom)` = `1`
- `uppercase`: `bool` = `false`
- `line_spacing`: `float` = `0.0`
- `autowrap_mode`: `int enum(Off,Arbitrary,Word,Word (Smart))` = `0`
- `justification_flags`: `int flags(Kashida Justification:1,Word Justification:2,Justify Only After Last Tab:8,Skip Last Line:32,Skip Last Line With Visible Characters:64,Do Not Skip Single Line:128)` = `163`
- `pixel_size`: `float` = `0.01`
- `curve_step`: `float` = `0.5`
- `depth`: `float` = `0.05`
- `width`: `float` = `500.0`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

## `Texture` : `Resource` `[instantiable]`

## `Texture2D` : `Texture` `[instantiable]`

## `Texture2DArray` : `ImageTextureLayered` `[instantiable]`

## `Texture2DArrayRD` : `TextureLayeredRD` `[instantiable]`

## `Texture2DRD` : `Texture2D` `[instantiable]`

## `Texture3D` : `Texture` `[instantiable]`

## `Texture3DRD` : `Texture3D` `[instantiable]`

## `TextureCubemapArrayRD` : `TextureLayeredRD` `[instantiable]`

## `TextureCubemapRD` : `TextureLayeredRD` `[instantiable]`

## `TextureLayered` : `Texture` `[instantiable]`

**Enums:**
- `LayeredType`: LAYERED_TYPE_2D_ARRAY=0, LAYERED_TYPE_CUBEMAP=1, LAYERED_TYPE_CUBEMAP_ARRAY=2

## `TextureLayeredRD` : `TextureLayered` `[abstract/singleton]`

## `TorusMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `inner_radius`: `float` = `0.5`
- `outer_radius`: `float` = `1.0`
- `rings`: `int` = `64`
- `ring_segments`: `int` = `32`

## `TubeTrailMesh` : `PrimitiveMesh` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `radial_steps`: `int` = `8`
- `sections`: `int` = `5`
- `section_length`: `float` = `0.2`
- `section_rings`: `int` = `3`
- `cap_top`: `bool` = `true`
- `cap_bottom`: `bool` = `true`
- `curve`: `Curve`

## `ViewportTexture` : `Texture2D` `[instantiable]`

**Properties:**
- `viewport_path`: `NodePath` = `NodePath("")`

## `VisualShader` : `Shader` `[instantiable]`

**Enums:**
- `Type`: TYPE_VERTEX=0, TYPE_FRAGMENT=1, TYPE_LIGHT=2, TYPE_START=3, TYPE_PROCESS=4, TYPE_COLLIDE=5, TYPE_START_CUSTOM=6, TYPE_PROCESS_CUSTOM=7, TYPE_SKY=8, TYPE_FOG=9, TYPE_TEXTURE_BLIT=10, TYPE_MAX=11
- `VaryingMode`: VARYING_MODE_VERTEX_TO_FRAG_LIGHT=0, VARYING_MODE_FRAG_TO_LIGHT=1, VARYING_MODE_MAX=2
- `VaryingType`: VARYING_TYPE_FLOAT=0, VARYING_TYPE_INT=1, VARYING_TYPE_UINT=2, VARYING_TYPE_VECTOR_2D=3, VARYING_TYPE_VECTOR_3D=4, VARYING_TYPE_VECTOR_4D=5, VARYING_TYPE_BOOLEAN=6, VARYING_TYPE_TRANSFORM=7, VARYING_TYPE_MAX=8

## `VisualShaderNode` : `Resource` `[abstract/singleton]`

**Properties:**
- `output_port_for_preview`: `int`
- `linked_parent_graph_frame`: `int`

**Enums:**
- `PortType`: PORT_TYPE_SCALAR=0, PORT_TYPE_SCALAR_INT=1, PORT_TYPE_SCALAR_UINT=2, PORT_TYPE_VECTOR_2D=3, PORT_TYPE_VECTOR_3D=4, PORT_TYPE_VECTOR_4D=5, PORT_TYPE_BOOLEAN=6, PORT_TYPE_TRANSFORM=7, PORT_TYPE_SAMPLER=8, PORT_TYPE_MAX=9

## `VisualShaderNodeBillboard` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `billboard_type`: `int enum(Disabled,Enabled,Y-Billboard,Particles)` = `1`
- `keep_scale`: `bool` = `false`

**Enums:**
- `BillboardType`: BILLBOARD_TYPE_DISABLED=0, BILLBOARD_TYPE_ENABLED=1, BILLBOARD_TYPE_FIXED_Y=2, BILLBOARD_TYPE_PARTICLES=3, BILLBOARD_TYPE_MAX=4

## `VisualShaderNodeBooleanConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `bool` = `false`

## `VisualShaderNodeBooleanParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `bool` = `false`

## `VisualShaderNodeClamp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Float,Int,UInt,Vector2,Vector3,Vector4)` = `0`

**Enums:**
- `OpType`: OP_TYPE_FLOAT=0, OP_TYPE_INT=1, OP_TYPE_UINT=2, OP_TYPE_VECTOR_2D=3, OP_TYPE_VECTOR_3D=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_MAX=6

## `VisualShaderNodeColorConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `Color` = `Color(1, 1, 1, 1)`

## `VisualShaderNodeColorFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Grayscale,HSV2RGB,RGB2HSV,Sepia,LinearToSRGB,SRGBToLinear)` = `0`

**Enums:**
- `Function`: FUNC_GRAYSCALE=0, FUNC_HSV2RGB=1, FUNC_RGB2HSV=2, FUNC_SEPIA=3, FUNC_LINEAR_TO_SRGB=4, FUNC_SRGB_TO_LINEAR=5, FUNC_MAX=6

## `VisualShaderNodeColorOp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(Screen,Difference,Darken,Lighten,Overlay,Dodge,Burn,Soft Light,Hard Light)` = `0`

**Enums:**
- `Operator`: OP_SCREEN=0, OP_DIFFERENCE=1, OP_DARKEN=2, OP_LIGHTEN=3, OP_OVERLAY=4, OP_DODGE=5, OP_BURN=6, OP_SOFT_LIGHT=7, OP_HARD_LIGHT=8, OP_MAX=9

## `VisualShaderNodeColorParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `Color` = `Color(1, 1, 1, 1)`

## `VisualShaderNodeComment` : `VisualShaderNodeFrame` `[instantiable]`

**Properties:**
- `description`: `String` = `""`

## `VisualShaderNodeCompare` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `type`: `int enum(Float,Int,UInt,Vector2,Vector3,Vector4,Boolean,Transform)` = `0`
- `function`: `int enum(a == b,a != b,a > b,a >= b,a < b,a <= b)` = `0`
- `condition`: `int enum(All,Any)` = `0`

**Enums:**
- `ComparisonType`: CTYPE_SCALAR=0, CTYPE_SCALAR_INT=1, CTYPE_SCALAR_UINT=2, CTYPE_VECTOR_2D=3, CTYPE_VECTOR_3D=4, CTYPE_VECTOR_4D=5, CTYPE_BOOLEAN=6, CTYPE_TRANSFORM=7, CTYPE_MAX=8
- `Function`: FUNC_EQUAL=0, FUNC_NOT_EQUAL=1, FUNC_GREATER_THAN=2, FUNC_GREATER_THAN_EQUAL=3, FUNC_LESS_THAN=4, FUNC_LESS_THAN_EQUAL=5, FUNC_MAX=6
- `Condition`: COND_ALL=0, COND_ANY=1, COND_MAX=2

## `VisualShaderNodeConstant` : `VisualShaderNode` `[abstract/singleton]`

## `VisualShaderNodeCubemap` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `source`: `int enum(Texture,SamplerPort)` = `0`
- `cube_map`: `Cubemap,CompressedCubemap,PlaceholderCubemap,TextureCubemapRD`
- `texture_type`: `int enum(Data,Color,Normal Map)` = `0`

**Enums:**
- `Source`: SOURCE_TEXTURE=0, SOURCE_PORT=1, SOURCE_MAX=2
- `TextureType`: TYPE_DATA=0, TYPE_COLOR=1, TYPE_NORMAL_MAP=2, TYPE_MAX=3

## `VisualShaderNodeCubemapParameter` : `VisualShaderNodeTextureParameter` `[instantiable]`

## `VisualShaderNodeCurveTexture` : `VisualShaderNodeResizableBase` `[instantiable]`

**Properties:**
- `texture`: `CurveTexture`

## `VisualShaderNodeCurveXYZTexture` : `VisualShaderNodeResizableBase` `[instantiable]`

**Properties:**
- `texture`: `CurveXYZTexture`

## `VisualShaderNodeCustom` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeDerivativeFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector3,Vector4)` = `0`
- `function`: `int enum(Sum,X,Y)` = `0`
- `precision`: `int enum(None,Coarse,Fine)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_3D=2, OP_TYPE_VECTOR_4D=3, OP_TYPE_MAX=4
- `Function`: FUNC_SUM=0, FUNC_X=1, FUNC_Y=2, FUNC_MAX=3
- `Precision`: PRECISION_NONE=0, PRECISION_COARSE=1, PRECISION_FINE=2, PRECISION_MAX=3

## `VisualShaderNodeDeterminant` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeDistanceFade` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeDotProduct` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeExpression` : `VisualShaderNodeGroupBase` `[instantiable]`

**Properties:**
- `expression`: `String` = `""`

## `VisualShaderNodeFaceForward` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeFloatConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `float` = `0.0`

## `VisualShaderNodeFloatFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Sin,Cos,Tan,ASin,ACos,ATan,SinH,CosH,TanH,Log,Exp,Sqrt,Abs,Sign,Floor,Round,Ceil,Fract,Saturate,Negate,ACosH,ASinH,ATanH,Degrees,Exp2,InverseSqrt,Log2,Radians,Reciprocal,RoundEven,Trunc,OneMinus)` = `13`

**Enums:**
- `Function`: FUNC_SIN=0, FUNC_COS=1, FUNC_TAN=2, FUNC_ASIN=3, FUNC_ACOS=4, FUNC_ATAN=5, FUNC_SINH=6, FUNC_COSH=7, FUNC_TANH=8, FUNC_LOG=9, FUNC_EXP=10, FUNC_SQRT=11, FUNC_ABS=12, FUNC_SIGN=13, FUNC_FLOOR=14, FUNC_ROUND=15, FUNC_CEIL=16, FUNC_FRACT=17, FUNC_SATURATE=18, FUNC_NEGATE=19, FUNC_ACOSH=20, FUNC_ASINH=21, FUNC_ATANH=22, FUNC_DEGREES=23, FUNC_EXP2=24, FUNC_INVERSE_SQRT=25, FUNC_LOG2=26, FUNC_RADIANS=27, FUNC_RECIPROCAL=28, FUNC_ROUNDEVEN=29, FUNC_TRUNC=30, FUNC_ONEMINUS=31, FUNC_MAX=32

## `VisualShaderNodeFloatOp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(Add,Subtract,Multiply,Divide,Remainder,Power,Max,Min,ATan2,Step)` = `0`

**Enums:**
- `Operator`: OP_ADD=0, OP_SUB=1, OP_MUL=2, OP_DIV=3, OP_MOD=4, OP_POW=5, OP_MAX=6, OP_MIN=7, OP_ATAN2=8, OP_STEP=9, OP_ENUM_SIZE=10

## `VisualShaderNodeFloatParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `hint`: `int enum(None,Range,Range+Step)` = `0`
- `min`: `float` = `0.0`
- `max`: `float` = `1.0`
- `step`: `float` = `0.1`
- `default_value_enabled`: `bool` = `false`
- `default_value`: `float` = `0.0`

**Enums:**
- `Hint`: HINT_NONE=0, HINT_RANGE=1, HINT_RANGE_STEP=2, HINT_MAX=3

## `VisualShaderNodeFrame` : `VisualShaderNodeResizableBase` `[instantiable]`

**Properties:**
- `title`: `String` = `"Title"`
- `tint_color_enabled`: `bool` = `false`
- `tint_color`: `Color` = `Color(0.3, 0.3, 0.3, 0.75)`
- `autoshrink`: `bool` = `true`
- `attached_nodes`: `PackedInt32Array` = `PackedInt32Array()`

## `VisualShaderNodeFresnel` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeGlobalExpression` : `VisualShaderNodeExpression` `[instantiable]`

## `VisualShaderNodeGroup` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `group`: `VisualShaderGroup`

## `VisualShaderNodeGroupBase` : `VisualShaderNodeResizableBase` `[abstract/singleton]`

## `VisualShaderNodeGroupInput` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeGroupOutput` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeIf` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeInput` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `input_name`: `StringName` = `"[None]"`

**Signals:** `input_type_changed()`

## `VisualShaderNodeIntConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `int` = `0`

## `VisualShaderNodeIntFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Abs,Negate,Sign,Bitwise NOT)` = `2`

**Enums:**
- `Function`: FUNC_ABS=0, FUNC_NEGATE=1, FUNC_SIGN=2, FUNC_BITWISE_NOT=3, FUNC_MAX=4

## `VisualShaderNodeIntOp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(Add,Subtract,Multiply,Divide,Remainder,Max,Min,Bitwise AND,Bitwise OR,Bitwise XOR,Bitwise Left Shift,Bitwise Right Shift)` = `0`

**Enums:**
- `Operator`: OP_ADD=0, OP_SUB=1, OP_MUL=2, OP_DIV=3, OP_MOD=4, OP_MAX=5, OP_MIN=6, OP_BITWISE_AND=7, OP_BITWISE_OR=8, OP_BITWISE_XOR=9, OP_BITWISE_LEFT_SHIFT=10, OP_BITWISE_RIGHT_SHIFT=11, OP_ENUM_SIZE=12

## `VisualShaderNodeIntParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `hint`: `int enum(None,Range,Range + Step,Enum)` = `0`
- `min`: `int` = `0`
- `max`: `int` = `100`
- `step`: `int` = `1`
- `enum_names`: `PackedStringArray` = `PackedStringArray()`
- `default_value_enabled`: `bool` = `false`
- `default_value`: `int` = `0`

**Enums:**
- `Hint`: HINT_NONE=0, HINT_RANGE=1, HINT_RANGE_STEP=2, HINT_ENUM=3, HINT_MAX=4

## `VisualShaderNodeIs` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Inf,NaN)` = `0`

**Enums:**
- `Function`: FUNC_IS_INF=0, FUNC_IS_NAN=1, FUNC_MAX=2

## `VisualShaderNodeLinearSceneDepth` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeMix` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector2Scalar,Vector3,Vector3Scalar,Vector4,Vector4Scalar)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_2D_SCALAR=2, OP_TYPE_VECTOR_3D=3, OP_TYPE_VECTOR_3D_SCALAR=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_VECTOR_4D_SCALAR=6, OP_TYPE_MAX=7

## `VisualShaderNodeMultiplyAdd` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector3,Vector4)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_3D=2, OP_TYPE_VECTOR_4D=3, OP_TYPE_MAX=4

## `VisualShaderNodeOuterProduct` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeOutput` : `VisualShaderNode` `[abstract/singleton]`

## `VisualShaderNodeParameter` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `parameter_name`: `StringName`
- `qualifier`: `int enum(None,Global,Instance,Instance + Index)`
- `instance_index`: `int`

**Enums:**
- `Qualifier`: QUAL_NONE=0, QUAL_GLOBAL=1, QUAL_INSTANCE=2, QUAL_INSTANCE_INDEX=3, QUAL_MAX=4

## `VisualShaderNodeParameterRef` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `parameter_name`: `StringName` = `"[None]"`

## `VisualShaderNodeParticleAccelerator` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `mode`: `int enum(Linear,Radial,Tangential)` = `0`

**Enums:**
- `Mode`: MODE_LINEAR=0, MODE_RADIAL=1, MODE_TANGENTIAL=2, MODE_MAX=3

## `VisualShaderNodeParticleBoxEmitter` : `VisualShaderNodeParticleEmitter` `[instantiable]`

## `VisualShaderNodeParticleConeVelocity` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeParticleEmit` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `flags`: `int flags(Position,RotScale,Velocity,Color,Custom)` = `31`

**Enums:**
- `EmitFlags`: EMIT_FLAG_POSITION=1, EMIT_FLAG_ROT_SCALE=2, EMIT_FLAG_VELOCITY=4, EMIT_FLAG_COLOR=8, EMIT_FLAG_CUSTOM=16

## `VisualShaderNodeParticleEmitter` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `mode_2d`: `bool`

## `VisualShaderNodeParticleMeshEmitter` : `VisualShaderNodeParticleEmitter` `[instantiable]`

**Properties:**
- `mesh`: `Mesh`
- `use_all_surfaces`: `bool` = `true`
- `surface_index`: `int` = `0`

## `VisualShaderNodeParticleMultiplyByAxisAngle` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `degrees_mode`: `bool` = `true`

## `VisualShaderNodeParticleOutput` : `VisualShaderNodeOutput` `[instantiable]`

## `VisualShaderNodeParticleRandomness` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector3,Vector4)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_3D=2, OP_TYPE_VECTOR_4D=3, OP_TYPE_MAX=4

## `VisualShaderNodeParticleRingEmitter` : `VisualShaderNodeParticleEmitter` `[instantiable]`

## `VisualShaderNodeParticleSphereEmitter` : `VisualShaderNodeParticleEmitter` `[instantiable]`

## `VisualShaderNodeProximityFade` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeRandomRange` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeRemap` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector2Scalar,Vector3,Vector3Scalar,Vector4,Vector4Scalar)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_2D_SCALAR=2, OP_TYPE_VECTOR_3D=3, OP_TYPE_VECTOR_3D_SCALAR=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_VECTOR_4D_SCALAR=6, OP_TYPE_MAX=7

## `VisualShaderNodeReroute` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeResizableBase` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `size`: `Vector2`

## `VisualShaderNodeRotationByAxis` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeSDFRaymarch` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeSDFToScreenUV` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeSample3D` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `source`: `int enum(Texture,SamplerPort)`

**Enums:**
- `Source`: SOURCE_TEXTURE=0, SOURCE_PORT=1, SOURCE_MAX=2

## `VisualShaderNodeScreenNormalWorldSpace` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeScreenUVToSDF` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeSmoothStep` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector2Scalar,Vector3,Vector3Scalar,Vector4,Vector4Scalar)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_2D_SCALAR=2, OP_TYPE_VECTOR_3D=3, OP_TYPE_VECTOR_3D_SCALAR=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_VECTOR_4D_SCALAR=6, OP_TYPE_MAX=7

## `VisualShaderNodeStep` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Scalar,Vector2,Vector2Scalar,Vector3,Vector3Scalar,Vector4,Vector4Scalar)` = `0`

**Enums:**
- `OpType`: OP_TYPE_SCALAR=0, OP_TYPE_VECTOR_2D=1, OP_TYPE_VECTOR_2D_SCALAR=2, OP_TYPE_VECTOR_3D=3, OP_TYPE_VECTOR_3D_SCALAR=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_VECTOR_4D_SCALAR=6, OP_TYPE_MAX=7

## `VisualShaderNodeSwitch` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `op_type`: `int enum(Float,Int,UInt,Vector2,Vector3,Vector4,Boolean,Transform)` = `0`

**Enums:**
- `OpType`: OP_TYPE_FLOAT=0, OP_TYPE_INT=1, OP_TYPE_UINT=2, OP_TYPE_VECTOR_2D=3, OP_TYPE_VECTOR_3D=4, OP_TYPE_VECTOR_4D=5, OP_TYPE_BOOLEAN=6, OP_TYPE_TRANSFORM=7, OP_TYPE_MAX=8

## `VisualShaderNodeTexture` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `source`: `int enum(Texture,Screen,Texture2D,NormalMap2D,Depth,SamplerPort,Normal3D,Roughness)` = `0`
- `texture`: `Texture2D`
- `texture_type`: `int enum(Data,Color,Normal Map)` = `0`

**Enums:**
- `Source`: SOURCE_TEXTURE=0, SOURCE_SCREEN=1, SOURCE_2D_TEXTURE=2, SOURCE_2D_NORMAL=3, SOURCE_DEPTH=4, SOURCE_PORT=5, SOURCE_3D_NORMAL=6, SOURCE_ROUGHNESS=7, SOURCE_MAX=8
- `TextureType`: TYPE_DATA=0, TYPE_COLOR=1, TYPE_NORMAL_MAP=2, TYPE_MAX=3

## `VisualShaderNodeTexture2DArray` : `VisualShaderNodeSample3D` `[instantiable]`

**Properties:**
- `texture_array`: `Texture2DArray,CompressedTexture2DArray,PlaceholderTexture2DArray,Texture2DArrayRD`

## `VisualShaderNodeTexture2DArrayParameter` : `VisualShaderNodeTextureParameter` `[instantiable]`

## `VisualShaderNodeTexture2DParameter` : `VisualShaderNodeTextureParameter` `[instantiable]`

## `VisualShaderNodeTexture3D` : `VisualShaderNodeSample3D` `[instantiable]`

**Properties:**
- `texture`: `Texture3D`

## `VisualShaderNodeTexture3DParameter` : `VisualShaderNodeTextureParameter` `[instantiable]`

## `VisualShaderNodeTextureParameter` : `VisualShaderNodeParameter` `[abstract/singleton]`

**Properties:**
- `texture_type`: `int enum(Data,Color,Normal Map,Anisotropic)`
- `color_default`: `int enum(White,Black,Transparent)`
- `texture_filter`: `int enum(Default,Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)`
- `texture_repeat`: `int enum(Default,Enabled,Disabled)`
- `texture_source`: `int enum(None,Screen,Depth,NormalRoughness)`

**Enums:**
- `TextureType`: TYPE_DATA=0, TYPE_COLOR=1, TYPE_NORMAL_MAP=2, TYPE_ANISOTROPY=3, TYPE_MAX=4
- `ColorDefault`: COLOR_DEFAULT_WHITE=0, COLOR_DEFAULT_BLACK=1, COLOR_DEFAULT_TRANSPARENT=2, COLOR_DEFAULT_MAX=3
- `TextureFilter`: FILTER_DEFAULT=0, FILTER_NEAREST=1, FILTER_LINEAR=2, FILTER_NEAREST_MIPMAP=3, FILTER_LINEAR_MIPMAP=4, FILTER_NEAREST_MIPMAP_ANISOTROPIC=5, FILTER_LINEAR_MIPMAP_ANISOTROPIC=6, FILTER_MAX=7
- `TextureRepeat`: REPEAT_DEFAULT=0, REPEAT_ENABLED=1, REPEAT_DISABLED=2, REPEAT_MAX=3
- `TextureSource`: SOURCE_NONE=0, SOURCE_SCREEN=1, SOURCE_DEPTH=2, SOURCE_NORMAL_ROUGHNESS=3, SOURCE_MAX=4

## `VisualShaderNodeTextureParameterTriplanar` : `VisualShaderNodeTextureParameter` `[instantiable]`

## `VisualShaderNodeTextureSDF` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeTextureSDFNormal` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeTransformCompose` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeTransformConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`

## `VisualShaderNodeTransformDecompose` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeTransformFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Inverse,Transpose)` = `0`

**Enums:**
- `Function`: FUNC_INVERSE=0, FUNC_TRANSPOSE=1, FUNC_MAX=2

## `VisualShaderNodeTransformOp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(A x B,B x A,A x B(per component),B x A(per component),A + B,A - B,B - A,A / B,B / A)` = `0`

**Enums:**
- `Operator`: OP_AxB=0, OP_BxA=1, OP_AxB_COMP=2, OP_BxA_COMP=3, OP_ADD=4, OP_A_MINUS_B=5, OP_B_MINUS_A=6, OP_A_DIV_B=7, OP_B_DIV_A=8, OP_MAX=9

## `VisualShaderNodeTransformParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`

## `VisualShaderNodeTransformVecMult` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(A x B,B x A,A x B (3x3),B x A (3x3))` = `0`

**Enums:**
- `Operator`: OP_AxB=0, OP_BxA=1, OP_3x3_AxB=2, OP_3x3_BxA=3, OP_MAX=4

## `VisualShaderNodeUIntConstant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `int` = `0`

## `VisualShaderNodeUIntFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Negate,Bitwise NOT)` = `0`

**Enums:**
- `Function`: FUNC_NEGATE=0, FUNC_BITWISE_NOT=1, FUNC_MAX=2

## `VisualShaderNodeUIntOp` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `operator`: `int enum(Add,Subtract,Multiply,Divide,Remainder,Max,Min,Bitwise AND,Bitwise OR,Bitwise XOR,Bitwise Left Shift,Bitwise Right Shift)` = `0`

**Enums:**
- `Operator`: OP_ADD=0, OP_SUB=1, OP_MUL=2, OP_DIV=3, OP_MOD=4, OP_MAX=5, OP_MIN=6, OP_BITWISE_AND=7, OP_BITWISE_OR=8, OP_BITWISE_XOR=9, OP_BITWISE_LEFT_SHIFT=10, OP_BITWISE_RIGHT_SHIFT=11, OP_ENUM_SIZE=12

## `VisualShaderNodeUIntParameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `int` = `0`

## `VisualShaderNodeUVFunc` : `VisualShaderNode` `[instantiable]`

**Properties:**
- `function`: `int enum(Panning,Scaling)` = `0`

**Enums:**
- `Function`: FUNC_PANNING=0, FUNC_SCALING=1, FUNC_MAX=2

## `VisualShaderNodeUVPolarCoord` : `VisualShaderNode` `[instantiable]`

## `VisualShaderNodeVarying` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `varying_name`: `StringName`
- `varying_type`: `int enum(Float,Int,Vector2,Vector3,Vector4,Boolean,Transform)`

## `VisualShaderNodeVaryingGetter` : `VisualShaderNodeVarying` `[instantiable]`

## `VisualShaderNodeVaryingSetter` : `VisualShaderNodeVarying` `[instantiable]`

## `VisualShaderNodeVec2Constant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `Vector2` = `Vector2(0, 0)`

## `VisualShaderNodeVec2Parameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `Vector2` = `Vector2(0, 0)`

## `VisualShaderNodeVec3Constant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `Vector3` = `Vector3(0, 0, 0)`

## `VisualShaderNodeVec3Parameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `Vector3` = `Vector3(0, 0, 0)`

## `VisualShaderNodeVec4Constant` : `VisualShaderNodeConstant` `[instantiable]`

**Properties:**
- `constant`: `Quaternion` = `Quaternion(0, 0, 0, 1)`

## `VisualShaderNodeVec4Parameter` : `VisualShaderNodeParameter` `[instantiable]`

**Properties:**
- `default_value_enabled`: `bool` = `false`
- `default_value`: `Vector4` = `Vector4(0, 0, 0, 0)`

## `VisualShaderNodeVectorBase` : `VisualShaderNode` `[abstract/singleton]`

**Properties:**
- `op_type`: `int enum(Vector2,Vector3,Vector4)`

**Enums:**
- `OpType`: OP_TYPE_VECTOR_2D=0, OP_TYPE_VECTOR_3D=1, OP_TYPE_VECTOR_4D=2, OP_TYPE_MAX=3

## `VisualShaderNodeVectorCompose` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeVectorDecompose` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeVectorDistance` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeVectorFunc` : `VisualShaderNodeVectorBase` `[instantiable]`

**Properties:**
- `function`: `int enum(Normalize,Saturate,Negate,Reciprocal,Abs,ACos,ACosH,ASin,ASinH,ATan,ATanH,Ceil,Cos,CosH,Degrees,Exp,Exp2,Floor,Fract,InverseSqrt,Log,Log2,Radians,Round,RoundEven,Sign,Sin,SinH,Sqrt,Tan,TanH,Trunc,OneMinus)` = `0`

**Enums:**
- `Function`: FUNC_NORMALIZE=0, FUNC_SATURATE=1, FUNC_NEGATE=2, FUNC_RECIPROCAL=3, FUNC_ABS=4, FUNC_ACOS=5, FUNC_ACOSH=6, FUNC_ASIN=7, FUNC_ASINH=8, FUNC_ATAN=9, FUNC_ATANH=10, FUNC_CEIL=11, FUNC_COS=12, FUNC_COSH=13, FUNC_DEGREES=14, FUNC_EXP=15, FUNC_EXP2=16, FUNC_FLOOR=17, FUNC_FRACT=18, FUNC_INVERSE_SQRT=19, FUNC_LOG=20, FUNC_LOG2=21, FUNC_RADIANS=22, FUNC_ROUND=23, FUNC_ROUNDEVEN=24, FUNC_SIGN=25, FUNC_SIN=26, FUNC_SINH=27, FUNC_SQRT=28, FUNC_TAN=29, FUNC_TANH=30, FUNC_TRUNC=31, FUNC_ONEMINUS=32, FUNC_MAX=33

## `VisualShaderNodeVectorLen` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeVectorOp` : `VisualShaderNodeVectorBase` `[instantiable]`

**Properties:**
- `operator`: `int enum(Add,Subtract,Multiply,Divide,Remainder,Power,Max,Min,Cross,ATan2,Reflect,Step)` = `0`

**Enums:**
- `Operator`: OP_ADD=0, OP_SUB=1, OP_MUL=2, OP_DIV=3, OP_MOD=4, OP_POW=5, OP_MAX=6, OP_MIN=7, OP_CROSS=8, OP_ATAN2=9, OP_REFLECT=10, OP_STEP=11, OP_ENUM_SIZE=12

## `VisualShaderNodeVectorRefract` : `VisualShaderNodeVectorBase` `[instantiable]`

## `VisualShaderNodeWorldPositionFromDepth` : `VisualShaderNode` `[instantiable]`

## `VoxelGIData` : `Resource` `[instantiable]`

**Properties:**
- `dynamic_range`: `float` = `2.0`
- `energy`: `float` = `1.0`
- `bias`: `float` = `1.5`
- `normal_bias`: `float` = `0.0`
- `propagation`: `float` = `0.5`
- `use_two_bounces`: `bool` = `true`
- `interior`: `bool` = `false`

## `World2D` : `Resource` `[instantiable]`

## `World3D` : `Resource` `[instantiable]`

**Properties:**
- `environment`: `Environment`
- `fallback_environment`: `Environment`
- `camera_attributes`: `CameraAttributesPractical,CameraAttributesPhysical`

