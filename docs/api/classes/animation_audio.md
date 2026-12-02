# Runtime ClassDB Reference: Animation, Rigging & Audio (`animation_audio`)

AnimationPlayer, AnimationTree, Animation/Library, Tween, AudioStreamPlayer*, AudioStream*, AudioEffect*, SkeletonProfile, BoneMap. (**100** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Property / Resource | Expected Type & Authoring Command |
| :--- | :--- | :--- |
| `AnimationPlayer` | `libraries` | `AnimationLibrary` containing `Animation` resources (`anim.create_library`, `anim.create`, `anim.add_track`, `anim.set_keyframes`) |
| `AudioStreamPlayer` / `2D` / `3D` | `stream` | `AudioStreamWAV`, `AudioStreamOggVorbis`, `AudioStreamMP3` |
| `BoneMap` | `profile` | `SkeletonProfileHumanoid` (`rig.generate_bone_map`, `rig.retarget_skeleton`) |

## `Animation` : `Resource` `[instantiable]`

**Properties:**
- `length`: `float` = `1.0`
- `loop_mode`: `int enum(None,Linear,Ping-Pong)` = `0`
- `step`: `float` = `0.033333335`
- `capture_included`: `bool` = `false`

**Enums:**
- `TrackType`: TYPE_VALUE=0, TYPE_POSITION_3D=1, TYPE_ROTATION_3D=2, TYPE_SCALE_3D=3, TYPE_BLEND_SHAPE=4, TYPE_METHOD=5, TYPE_BEZIER=6, TYPE_AUDIO=7, TYPE_ANIMATION=8
- `InterpolationType`: INTERPOLATION_NEAREST=0, INTERPOLATION_LINEAR=1, INTERPOLATION_CUBIC=2, INTERPOLATION_LINEAR_ANGLE=3, INTERPOLATION_CUBIC_ANGLE=4, INTERPOLATION_MAKIMA=5, INTERPOLATION_MAKIMA_ANGLE=6
- `UpdateMode`: UPDATE_CONTINUOUS=0, UPDATE_DISCRETE=1, UPDATE_CAPTURE=2
- `LoopMode`: LOOP_NONE=0, LOOP_LINEAR=1, LOOP_PINGPONG=2
- `LoopedFlag`: LOOPED_FLAG_NONE=0, LOOPED_FLAG_END=1, LOOPED_FLAG_START=2
- `FindMode`: FIND_MODE_NEAREST=0, FIND_MODE_APPROX=1, FIND_MODE_EXACT=2

## `AnimationLibrary` : `Resource` `[instantiable]`

**Signals:** `animation_added(anim_name: StringName)`, `animation_removed(anim_name: StringName)`, `animation_renamed(old_name: StringName, new_name: StringName)`, `animation_changed(anim_name: StringName)`

## `AnimationMixer` : `Node` `[abstract/singleton]`

**Properties:**
- `active`: `bool`
- `deterministic`: `bool`
- `reset_on_save`: `bool`
- `root_node`: `NodePath`
- `root_motion_track`: `NodePath`
- `root_motion_local`: `bool`
- `audio_max_polyphony`: `int`
- `callback_mode_process`: `int enum(Physics,Idle,Manual)`
- `callback_mode_method`: `int enum(Deferred,Immediate)`
- `callback_mode_discrete`: `int enum(Dominant,Recessive,Force Continuous)`

**Enums:**
- `AnimationCallbackModeProcess`: ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS=0, ANIMATION_CALLBACK_MODE_PROCESS_IDLE=1, ANIMATION_CALLBACK_MODE_PROCESS_MANUAL=2
- `AnimationCallbackModeMethod`: ANIMATION_CALLBACK_MODE_METHOD_DEFERRED=0, ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE=1
- `AnimationCallbackModeDiscrete`: ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT=0, ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE=1, ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS=2

**Signals:** `animation_list_changed()`, `animation_libraries_updated()`, `animation_finished(anim_name: StringName)`, `animation_started(anim_name: StringName)`, `caches_cleared()`, `mixer_applied()`, `mixer_updated()`

## `AnimationNode` : `Resource` `[instantiable]`

**Properties:**
- `filter_enabled`: `bool`

**Enums:**
- `FilterAction`: FILTER_IGNORE=0, FILTER_PASS=1, FILTER_STOP=2, FILTER_BLEND=3

**Signals:** `tree_changed()`, `node_updated(object_id: int)`, `animation_node_renamed(object_id: int, old_name: String, new_name: String)`, `animation_node_removed(object_id: int, node_name: String)`

## `AnimationNodeAdd2` : `AnimationNodeSync` `[instantiable]`

## `AnimationNodeAdd3` : `AnimationNodeSync` `[instantiable]`

## `AnimationNodeAnimation` : `AnimationRootNode` `[instantiable]`

**Properties:**
- `animation`: `StringName` = `&""`
- `play_mode`: `int enum(Forward,Backward)` = `0`
- `advance_on_start`: `bool` = `false`
- `use_custom_timeline`: `bool` = `false`
- `timeline_length`: `float`
- `stretch_time_scale`: `bool`
- `start_offset`: `float`
- `loop_mode`: `int enum(None,Linear,Ping-Pong)`

**Enums:**
- `PlayMode`: PLAY_MODE_FORWARD=0, PLAY_MODE_BACKWARD=1

## `AnimationNodeBlend2` : `AnimationNodeSync` `[instantiable]`

## `AnimationNodeBlend3` : `AnimationNodeSync` `[instantiable]`

## `AnimationNodeBlendSpace1D` : `AnimationRootNode` `[instantiable]`

**Properties:**
- `min_space`: `float` = `-1.0`
- `max_space`: `float` = `1.0`
- `snap`: `float` = `0.1`
- `value_label`: `String` = `"value"`
- `blend_mode`: `int enum(Interpolated,Discrete,Carry)` = `0`
- `sync_mode`: `int enum(None,Independent,Cyclic Mutable,Cyclic Constant)` = `0`
- `cyclic_length`: `float` = `0.0`

**Enums:**
- `BlendMode`: BLEND_MODE_INTERPOLATED=0, BLEND_MODE_DISCRETE=1, BLEND_MODE_DISCRETE_CARRY=2
- `SyncMode`: SYNC_MODE_NONE=0, SYNC_MODE_INDEPENDENT=1, SYNC_MODE_CYCLIC_MUTABLE=2, SYNC_MODE_CYCLIC_CONSTANT=3

## `AnimationNodeBlendSpace2D` : `AnimationRootNode` `[instantiable]`

**Properties:**
- `auto_triangles`: `bool` = `true`
- `min_space`: `Vector2` = `Vector2(-1, -1)`
- `max_space`: `Vector2` = `Vector2(1, 1)`
- `snap`: `Vector2` = `Vector2(0.1, 0.1)`
- `x_label`: `String` = `"x"`
- `y_label`: `String` = `"y"`
- `blend_mode`: `int enum(Interpolated,Discrete,Carry)` = `0`
- `sync_mode`: `int enum(None,Independent,Cyclic Mutable,Cyclic Constant)` = `0`
- `cyclic_length`: `float` = `0.0`

**Enums:**
- `BlendMode`: BLEND_MODE_INTERPOLATED=0, BLEND_MODE_DISCRETE=1, BLEND_MODE_DISCRETE_CARRY=2
- `SyncMode`: SYNC_MODE_NONE=0, SYNC_MODE_INDEPENDENT=1, SYNC_MODE_CYCLIC_MUTABLE=2, SYNC_MODE_CYCLIC_CONSTANT=3

**Signals:** `triangles_updated()`

## `AnimationNodeBlendTree` : `AnimationRootNode` `[instantiable]`

**Properties:**
- `graph_offset`: `Vector2` = `Vector2(0, 0)`

**Signals:** `node_changed(node_name: StringName)`

## `AnimationNodeExtension` : `AnimationNode` `[instantiable]`

## `AnimationNodeObserver` : `Resource` `[abstract/singleton]`

## `AnimationNodeObserverBlendSpace` : `AnimationNodeObserver` `[instantiable]`

**Signals:** `closest_point_changed(closest_point_name: StringName)`

## `AnimationNodeObserverOneShot` : `AnimationNodeObserver` `[instantiable]`

**Signals:** `started()`, `fade_in_finished()`, `fade_out_started()`, `finished()`

## `AnimationNodeObserverTransition` : `AnimationNodeObserver` `[instantiable]`

**Signals:** `state_started(state: String)`, `state_finished(state: String)`

## `AnimationNodeOneShot` : `AnimationNodeSync` `[instantiable]`

**Properties:**
- `mix_mode`: `int enum(Blend,Add)` = `0`
- `fadein_time`: `float` = `0.0`
- `fadein_curve`: `Curve`
- `fadeout_time`: `float` = `0.0`
- `fadeout_curve`: `Curve`
- `break_loop_at_end`: `bool` = `false`
- `abort_on_reset`: `bool` = `false`
- `autorestart`: `bool` = `false`
- `autorestart_delay`: `float` = `1.0`
- `autorestart_random_delay`: `float` = `0.0`

**Enums:**
- `OneShotRequest`: ONE_SHOT_REQUEST_NONE=0, ONE_SHOT_REQUEST_FIRE=1, ONE_SHOT_REQUEST_ABORT=2, ONE_SHOT_REQUEST_FADE_OUT=3
- `MixMode`: MIX_MODE_BLEND=0, MIX_MODE_ADD=1

## `AnimationNodeOutput` : `AnimationNode` `[instantiable]`

## `AnimationNodeStateMachine` : `AnimationRootNode` `[instantiable]`

**Properties:**
- `state_machine_type`: `int enum(Root,Nested,Grouped)` = `0`
- `allow_transition_to_self`: `bool` = `false`
- `reset_ends`: `bool` = `false`

**Enums:**
- `StateMachineType`: STATE_MACHINE_TYPE_ROOT=0, STATE_MACHINE_TYPE_NESTED=1, STATE_MACHINE_TYPE_GROUPED=2

## `AnimationNodeStateMachinePlayback` : `Resource` `[instantiable]`

**Signals:** `state_started(state: StringName)`, `state_finished(state: StringName)`

## `AnimationNodeStateMachineTransition` : `Resource` `[instantiable]`

**Properties:**
- `xfade_time`: `float` = `0.0`
- `xfade_curve`: `Curve`
- `break_loop_at_end`: `bool` = `false`
- `reset`: `bool` = `true`
- `priority`: `int` = `1`
- `switch_mode`: `int enum(Immediate,Sync,At End)` = `0`
- `advance_mode`: `int enum(Disabled,Enabled,Auto)` = `1`
- `advance_condition`: `StringName` = `&""`
- `advance_expression`: `String` = `""`

**Enums:**
- `SwitchMode`: SWITCH_MODE_IMMEDIATE=0, SWITCH_MODE_SYNC=1, SWITCH_MODE_AT_END=2
- `AdvanceMode`: ADVANCE_MODE_DISABLED=0, ADVANCE_MODE_ENABLED=1, ADVANCE_MODE_AUTO=2

**Signals:** `advance_condition_changed()`

## `AnimationNodeSub2` : `AnimationNodeSync` `[instantiable]`

## `AnimationNodeSync` : `AnimationNode` `[instantiable]`

**Properties:**
- `sync`: `bool` = `false`

## `AnimationNodeTimeScale` : `AnimationNode` `[instantiable]`

## `AnimationNodeTimeSeek` : `AnimationNode` `[instantiable]`

**Properties:**
- `explicit_elapse`: `bool` = `true`

## `AnimationNodeTransition` : `AnimationNodeSync` `[instantiable]`

**Properties:**
- `xfade_time`: `float` = `0.0`
- `xfade_curve`: `Curve`
- `allow_transition_to_self`: `bool` = `false`
- `input_count`: `int` = `0`

## `AnimationPlayer` : `AnimationMixer` `[instantiable]`

**Properties:**
- `current_animation`: `StringName` = `&""`
- `autoplay`: `StringName` = `&""`
- `playback_auto_capture`: `bool` = `true`
- `playback_auto_capture_duration`: `float` = `-1.0`
- `playback_auto_capture_transition_type`: `int enum(Linear,Sine,Quint,Quart,Quad,Expo,Elastic,Cubic,Circ,Bounce,Back,Spring)` = `0`
- `playback_auto_capture_ease_type`: `int enum(In,Out,InOut,OutIn)` = `0`
- `playback_default_blend_time`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`
- `movie_quit_on_finish`: `bool` = `false`
- `clear_cache_on_stop`: `bool` = `true`

**Enums:**
- `AnimationProcessCallback`: ANIMATION_PROCESS_PHYSICS=0, ANIMATION_PROCESS_IDLE=1, ANIMATION_PROCESS_MANUAL=2
- `AnimationMethodCallMode`: ANIMATION_METHOD_CALL_DEFERRED=0, ANIMATION_METHOD_CALL_IMMEDIATE=1

**Signals:** `current_animation_changed(anim_name: StringName)`, `animation_changed(old_name: StringName, new_name: StringName)`

## `AnimationRootNode` : `AnimationNode` `[instantiable]`

## `AnimationTree` : `AnimationMixer` `[instantiable]`

**Properties:**
- `tree_root`: `AnimationRootNode`
- `advance_expression_base_node`: `NodePath` = `NodePath(".")`
- `anim_player`: `NodePath` = `NodePath("")`

**Enums:**
- `AnimationProcessCallback`: ANIMATION_PROCESS_PHYSICS=0, ANIMATION_PROCESS_IDLE=1, ANIMATION_PROCESS_MANUAL=2

**Signals:** `animation_player_changed()`

## `AudioBusLayout` : `Resource` `[instantiable]`

## `AudioEffect` : `Resource` `[instantiable]`

## `AudioEffectAmplify` : `AudioEffect` `[instantiable]`

**Properties:**
- `volume_db`: `float` = `0.0`

## `AudioEffectBandLimitFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectBandPassFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectCapture` : `AudioEffect` `[instantiable]`

**Properties:**
- `buffer_length`: `float` = `0.1`

## `AudioEffectChorus` : `AudioEffect` `[instantiable]`

**Properties:**
- `voice_count`: `int` = `2`
- `dry`: `float` = `1.0`
- `wet`: `float` = `0.5`
- `voice/1/delay_ms`: `float` = `15.0`
- `voice/1/rate_hz`: `float` = `0.8`
- `voice/1/depth_ms`: `float` = `2.0`
- `voice/1/level_db`: `float` = `0.0`
- `voice/1/cutoff_hz`: `float` = `8000.0`
- `voice/1/pan`: `float` = `-0.5`
- `voice/2/delay_ms`: `float` = `20.0`
- `voice/2/rate_hz`: `float` = `1.2`
- `voice/2/depth_ms`: `float` = `3.0`
- `voice/2/level_db`: `float` = `0.0`
- `voice/2/cutoff_hz`: `float` = `8000.0`
- `voice/2/pan`: `float` = `0.5`
- `voice/3/delay_ms`: `float`
- `voice/3/rate_hz`: `float`
- `voice/3/depth_ms`: `float`
- `voice/3/level_db`: `float`
- `voice/3/cutoff_hz`: `float`
- `voice/3/pan`: `float`
- `voice/4/delay_ms`: `float`
- `voice/4/rate_hz`: `float`
- `voice/4/depth_ms`: `float`
- `voice/4/level_db`: `float`
- `voice/4/cutoff_hz`: `float`
- `voice/4/pan`: `float`

## `AudioEffectCompressor` : `AudioEffect` `[instantiable]`

**Properties:**
- `threshold`: `float` = `0.0`
- `ratio`: `float` = `4.0`
- `gain`: `float` = `0.0`
- `attack_us`: `float` = `20.0`
- `release_ms`: `float` = `250.0`
- `mix`: `float` = `1.0`
- `sidechain`: `StringName` = `&""`

## `AudioEffectDelay` : `AudioEffect` `[instantiable]`

**Properties:**
- `dry`: `float` = `1.0`
- `tap1_active`: `bool` = `true`
- `tap1_delay_ms`: `float` = `250.0`
- `tap1_level_db`: `float` = `-6.0`
- `tap1_pan`: `float` = `0.2`
- `tap2_active`: `bool` = `true`
- `tap2_delay_ms`: `float` = `500.0`
- `tap2_level_db`: `float` = `-12.0`
- `tap2_pan`: `float` = `-0.4`
- `feedback_active`: `bool` = `false`
- `feedback_delay_ms`: `float` = `340.0`
- `feedback_level_db`: `float` = `-6.0`
- `feedback_lowpass`: `float` = `16000.0`

## `AudioEffectDistortion` : `AudioEffect` `[instantiable]`

**Properties:**
- `mode`: `int enum(Clip,ATan,LoFi,Overdrive,Wave Shape)` = `0`
- `pre_gain`: `float` = `0.0`
- `keep_hf_hz`: `float` = `16000.0`
- `drive`: `float` = `0.0`
- `post_gain`: `float` = `0.0`

**Enums:**
- `Mode`: MODE_CLIP=0, MODE_ATAN=1, MODE_LOFI=2, MODE_OVERDRIVE=3, MODE_WAVESHAPE=4

## `AudioEffectEQ` : `AudioEffect` `[instantiable]`

## `AudioEffectEQ10` : `AudioEffectEQ` `[instantiable]`

## `AudioEffectEQ21` : `AudioEffectEQ` `[instantiable]`

## `AudioEffectEQ6` : `AudioEffectEQ` `[instantiable]`

## `AudioEffectFilter` : `AudioEffect` `[instantiable]`

**Properties:**
- `cutoff_hz`: `float` = `2000.0`
- `resonance`: `float` = `0.5`
- `gain`: `float` = `1.0`
- `db`: `int enum(6 dB,12 dB,18 dB,24 dB)` = `0`

**Enums:**
- `FilterDB`: FILTER_6DB=0, FILTER_12DB=1, FILTER_18DB=2, FILTER_24DB=3

## `AudioEffectHardLimiter` : `AudioEffect` `[instantiable]`

**Properties:**
- `pre_gain_db`: `float` = `0.0`
- `ceiling_db`: `float` = `-0.3`
- `release`: `float` = `0.1`

## `AudioEffectHighPassFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectHighShelfFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectInstance` : `RefCounted` `[instantiable]`

## `AudioEffectLimiter` : `AudioEffect` `[instantiable]`

**Properties:**
- `ceiling_db`: `float` = `-0.1`
- `threshold_db`: `float` = `0.0`
- `soft_clip_db`: `float` = `2.0`
- `soft_clip_ratio`: `float` = `10.0`

## `AudioEffectLowPassFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectLowShelfFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectNotchFilter` : `AudioEffectFilter` `[instantiable]`

## `AudioEffectPanner` : `AudioEffect` `[instantiable]`

**Properties:**
- `pan`: `float` = `0.0`

## `AudioEffectPhaser` : `AudioEffect` `[instantiable]`

**Properties:**
- `range_min_hz`: `float` = `440.0`
- `range_max_hz`: `float` = `1600.0`
- `rate_hz`: `float` = `0.5`
- `feedback`: `float` = `0.7`
- `depth`: `float` = `1.0`

## `AudioEffectPitchShift` : `AudioEffect` `[instantiable]`

**Properties:**
- `pitch_scale`: `float` = `1.0`
- `oversampling`: `float` = `4`
- `fft_size`: `int enum(256,512,1024,2048,4096)` = `3`

**Enums:**
- `FFTSize`: FFT_SIZE_256=0, FFT_SIZE_512=1, FFT_SIZE_1024=2, FFT_SIZE_2048=3, FFT_SIZE_4096=4, FFT_SIZE_MAX=5

## `AudioEffectRecord` : `AudioEffect` `[instantiable]`

**Properties:**
- `format`: `int enum(8-Bit,16-Bit,IMA ADPCM,Quite OK Audio)` = `1`

## `AudioEffectReverb` : `AudioEffect` `[instantiable]`

**Properties:**
- `predelay_msec`: `float` = `150.0`
- `predelay_feedback`: `float` = `0.4`
- `room_size`: `float` = `0.8`
- `damping`: `float` = `0.5`
- `spread`: `float` = `1.0`
- `hipass`: `float` = `0.0`
- `dry`: `float` = `1.0`
- `wet`: `float` = `0.5`

## `AudioEffectSpectrumAnalyzer` : `AudioEffect` `[instantiable]`

**Properties:**
- `buffer_length`: `float` = `2.0`
- `fft_size`: `int enum(256,512,1024,2048,4096)` = `2`

**Enums:**
- `FFTSize`: FFT_SIZE_256=0, FFT_SIZE_512=1, FFT_SIZE_1024=2, FFT_SIZE_2048=3, FFT_SIZE_4096=4, FFT_SIZE_MAX=5

## `AudioEffectSpectrumAnalyzerInstance` : `AudioEffectInstance` `[abstract/singleton]`

**Enums:**
- `MagnitudeMode`: MAGNITUDE_AVERAGE=0, MAGNITUDE_MAX=1

## `AudioEffectStereoEnhance` : `AudioEffect` `[instantiable]`

**Properties:**
- `pan_pullout`: `float` = `1.0`
- `time_pullout_ms`: `float` = `0.0`
- `surround`: `float` = `0.0`

## `AudioListener2D` : `Node2D` `[instantiable]`

## `AudioListener3D` : `Node3D` `[instantiable]`

**Properties:**
- `doppler_tracking`: `int enum(Disabled,Idle,Physics)` = `0`

**Enums:**
- `DopplerTracking`: DOPPLER_TRACKING_DISABLED=0, DOPPLER_TRACKING_IDLE_STEP=1, DOPPLER_TRACKING_PHYSICS_STEP=2

## `AudioSample` : `RefCounted` `[instantiable]`

## `AudioSamplePlayback` : `RefCounted` `[instantiable]`

## `AudioStream` : `Resource` `[instantiable]`

**Signals:** `parameter_list_changed()`

## `AudioStreamGenerator` : `AudioStream` `[instantiable]`

**Properties:**
- `mix_rate_mode`: `int enum(System Output Rate,System Input Rate,Custom Rate)` = `2`
- `mix_rate`: `float` = `44100.0`
- `buffer_length`: `float` = `0.5`

**Enums:**
- `AudioStreamGeneratorMixRate`: MIX_RATE_OUTPUT=0, MIX_RATE_INPUT=1, MIX_RATE_CUSTOM=2, MIX_RATE_MAX=3

## `AudioStreamGeneratorPlayback` : `AudioStreamPlaybackResampled` `[abstract/singleton]`

## `AudioStreamInteractive` : `AudioStream` `[instantiable]`

**Properties:**
- `clip_count`: `int` = `0`
- `initial_clip`: `int` = `0`

**Enums:**
- `TransitionFromTime`: TRANSITION_FROM_TIME_IMMEDIATE=0, TRANSITION_FROM_TIME_NEXT_BEAT=1, TRANSITION_FROM_TIME_NEXT_BAR=2, TRANSITION_FROM_TIME_END=3
- `TransitionToTime`: TRANSITION_TO_TIME_SAME_POSITION=0, TRANSITION_TO_TIME_START=1, TRANSITION_TO_TIME_PREVIOUS_POSITION=2
- `FadeMode`: FADE_DISABLED=0, FADE_IN=1, FADE_OUT=2, FADE_CROSS=3, FADE_AUTOMATIC=4
- `AutoAdvanceMode`: AUTO_ADVANCE_DISABLED=0, AUTO_ADVANCE_ENABLED=1, AUTO_ADVANCE_RETURN_TO_HOLD=2

## `AudioStreamMP3` : `AudioStream` `[instantiable]`

**Properties:**
- `data`: `PackedByteArray` = `PackedByteArray()`
- `bpm`: `float` = `0.0`
- `beat_count`: `int` = `0`
- `bar_beats`: `int` = `4`
- `loop`: `bool` = `false`
- `loop_offset`: `float` = `0.0`

## `AudioStreamMicrophone` : `AudioStream` `[instantiable]`

## `AudioStreamOggVorbis` : `AudioStream` `[instantiable]`

**Properties:**
- `packet_sequence`: `Object`
- `bpm`: `float` = `0.0`
- `beat_count`: `int` = `0`
- `bar_beats`: `int` = `4`
- `tags`: `Dictionary` = `{}`
- `loop`: `bool` = `false`
- `loop_offset`: `float` = `0.0`

## `AudioStreamPlayback` : `RefCounted` `[instantiable]`

## `AudioStreamPlaybackInteractive` : `AudioStreamPlayback` `[abstract/singleton]`

## `AudioStreamPlaybackOggVorbis` : `AudioStreamPlaybackResampled` `[instantiable]`

## `AudioStreamPlaybackPlaylist` : `AudioStreamPlayback` `[abstract/singleton]`

## `AudioStreamPlaybackPolyphonic` : `AudioStreamPlayback` `[abstract/singleton]`

## `AudioStreamPlaybackResampled` : `AudioStreamPlayback` `[instantiable]`

## `AudioStreamPlaybackSynchronized` : `AudioStreamPlayback` `[abstract/singleton]`

## `AudioStreamPlayer` : `Node` `[instantiable]`

**Properties:**
- `stream`: `AudioStream`
- `volume_db`: `float` = `0.0`
- `pitch_scale`: `float` = `1.0`
- `playing`: `bool` = `false`
- `autoplay`: `bool` = `false`
- `stream_paused`: `bool` = `false`
- `mix_target`: `int enum(Stereo,Surround,Center)` = `0`
- `max_polyphony`: `int` = `1`
- `bus`: `StringName` = `&"Master"`
- `playback_type`: `int enum(Default,Stream,Sample)` = `0`

**Enums:**
- `MixTarget`: MIX_TARGET_STEREO=0, MIX_TARGET_SURROUND=1, MIX_TARGET_CENTER=2

**Signals:** `finished()`

## `AudioStreamPlayer2D` : `Node2D` `[instantiable]`

**Properties:**
- `stream`: `AudioStream`
- `volume_db`: `float` = `0.0`
- `pitch_scale`: `float` = `1.0`
- `playing`: `bool` = `false`
- `autoplay`: `bool` = `false`
- `stream_paused`: `bool` = `false`
- `max_distance`: `float` = `2000.0`
- `attenuation`: `float` = `1.0`
- `max_polyphony`: `int` = `1`
- `panning_strength`: `float` = `1.0`
- `bus`: `StringName` = `&"Master"`
- `area_mask`: `int` = `0`
- `playback_type`: `int enum(Default,Stream,Sample)` = `0`

**Signals:** `finished()`

## `AudioStreamPlayer3D` : `Node3D` `[instantiable]`

**Properties:**
- `stream`: `AudioStream`
- `attenuation_model`: `int enum(Inverse,Inverse Square,Logarithmic,Disabled)` = `0`
- `volume_db`: `float` = `0.0`
- `unit_size`: `float` = `10.0`
- `max_db`: `float` = `3.0`
- `pitch_scale`: `float` = `1.0`
- `playing`: `bool` = `false`
- `autoplay`: `bool` = `false`
- `stream_paused`: `bool` = `false`
- `max_distance`: `float` = `0.0`
- `max_polyphony`: `int` = `1`
- `panning_strength`: `float` = `1.0`
- `bus`: `StringName` = `&"Master"`
- `area_mask`: `int` = `0`
- `playback_type`: `int enum(Default,Stream,Sample)` = `0`
- `emission_angle_enabled`: `bool` = `false`
- `emission_angle_degrees`: `float` = `45.0`
- `emission_angle_filter_attenuation_db`: `float` = `-12.0`
- `attenuation_filter_cutoff_hz`: `float` = `5000.0`
- `attenuation_filter_db`: `float` = `-24.0`
- `doppler_tracking`: `int enum(Disabled,Idle,Physics)` = `0`

**Enums:**
- `AttenuationModel`: ATTENUATION_INVERSE_DISTANCE=0, ATTENUATION_INVERSE_SQUARE_DISTANCE=1, ATTENUATION_LOGARITHMIC=2, ATTENUATION_DISABLED=3
- `DopplerTracking`: DOPPLER_TRACKING_DISABLED=0, DOPPLER_TRACKING_IDLE_STEP=1, DOPPLER_TRACKING_PHYSICS_STEP=2

**Signals:** `finished()`

## `AudioStreamPlaylist` : `AudioStream` `[instantiable]`

**Properties:**
- `shuffle`: `bool` = `false`
- `loop`: `bool` = `true`
- `fade_time`: `float` = `0.3`
- `stream_count`: `int` = `0`

## `AudioStreamPolyphonic` : `AudioStream` `[instantiable]`

**Properties:**
- `polyphony`: `int` = `32`

## `AudioStreamRandomizer` : `AudioStream` `[instantiable]`

**Properties:**
- `playback_mode`: `int enum(Random (Avoid Repeats),Random,Sequential)` = `0`
- `random_pitch`: `float` = `1.0`
- `random_pitch_semitones`: `float` = `0.0`
- `random_volume_offset_db`: `float` = `0.0`
- `streams`: `Nil`
- `streams_count`: `int` = `0`

**Enums:**
- `PlaybackMode`: PLAYBACK_RANDOM_NO_REPEATS=0, PLAYBACK_RANDOM=1, PLAYBACK_SEQUENTIAL=2

## `AudioStreamSynchronized` : `AudioStream` `[instantiable]`

**Properties:**
- `stream_count`: `int` = `0`

## `AudioStreamWAV` : `AudioStream` `[instantiable]`

**Properties:**
- `data`: `PackedByteArray` = `PackedByteArray()`
- `format`: `int enum(8-Bit,16-Bit,IMA ADPCM,Quite OK Audio)` = `0`
- `loop_mode`: `int enum(Disabled,Forward,Ping-Pong,Backward)` = `0`
- `loop_begin`: `int` = `0`
- `loop_end`: `int` = `0`
- `mix_rate`: `int` = `44100`
- `stereo`: `bool` = `false`
- `tags`: `Dictionary` = `{}`

**Enums:**
- `Format`: FORMAT_8_BITS=0, FORMAT_16_BITS=1, FORMAT_IMA_ADPCM=2, FORMAT_QOA=3
- `LoopMode`: LOOP_DISABLED=0, LOOP_FORWARD=1, LOOP_PINGPONG=2, LOOP_BACKWARD=3

## `AwaitTweener` : `Tweener` `[instantiable]`

## `BoneMap` : `Resource` `[instantiable]`

**Properties:**
- `profile`: `SkeletonProfile`
- `bonemap`: `Nil`

**Signals:** `bone_map_updated()`, `profile_updated()`

## `CallbackTweener` : `Tweener` `[instantiable]`

## `IntervalTweener` : `Tweener` `[instantiable]`

## `MethodTweener` : `Tweener` `[instantiable]`

## `PropertyTweener` : `Tweener` `[instantiable]`

## `SkeletonProfile` : `Resource` `[instantiable]`

**Properties:**
- `root_bone`: `StringName` = `&""`
- `scale_base_bone`: `StringName` = `&""`
- `group_size`: `int` = `0`
- `bone_size`: `int` = `0`

**Enums:**
- `TailDirection`: TAIL_DIRECTION_AVERAGE_CHILDREN=0, TAIL_DIRECTION_SPECIFIC_CHILD=1, TAIL_DIRECTION_END=2

**Signals:** `profile_updated()`

## `SkeletonProfileHumanoid` : `SkeletonProfile` `[instantiable]`

## `Skin` : `Resource` `[instantiable]`

## `SkinReference` : `RefCounted` `[abstract/singleton]`

## `SubtweenTweener` : `Tweener` `[instantiable]`

## `Tween` : `RefCounted` `[instantiable]`

**Enums:**
- `TweenProcessMode`: TWEEN_PROCESS_PHYSICS=0, TWEEN_PROCESS_IDLE=1
- `TweenPauseMode`: TWEEN_PAUSE_BOUND=0, TWEEN_PAUSE_STOP=1, TWEEN_PAUSE_PROCESS=2
- `TransitionType`: TRANS_LINEAR=0, TRANS_SINE=1, TRANS_QUINT=2, TRANS_QUART=3, TRANS_QUAD=4, TRANS_EXPO=5, TRANS_ELASTIC=6, TRANS_CUBIC=7, TRANS_CIRC=8, TRANS_BOUNCE=9, TRANS_BACK=10, TRANS_SPRING=11
- `EaseType`: EASE_IN=0, EASE_OUT=1, EASE_IN_OUT=2, EASE_OUT_IN=3

**Signals:** `step_finished(idx: int)`, `loop_finished(loop_count: int)`, `finished()`

## `Tweener` : `RefCounted` `[abstract/singleton]`

**Signals:** `finished()`

