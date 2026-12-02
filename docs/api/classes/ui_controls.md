# Runtime ClassDB Reference: UI Controls (Control) (`ui_controls`)

Layout containers, labels, buttons, inputs, rects, progress bars, trees, and popups. (**63** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Child / Property | Expected Type |
| :--- | :--- | :--- |
| `CanvasLayer` | Child `Control` / `ColorRect` / `Label` / `VBoxContainer` | Screen-space HUD overlay over 3D/2D scenes |
| `Control` | `theme` | `Theme` resource |
| `TextureRect` | `texture` | `Texture2D` |
| `Label` / `Button` | `text` | `String` |

## `AspectRatioContainer` : `Container` `[instantiable]`

**Properties:**
- `ratio`: `float` = `1.0`
- `stretch_mode`: `int enum(Width Controls Height,Height Controls Width,Fit,Cover)` = `2`
- `alignment_horizontal`: `int enum(Begin,Center,End)` = `1`
- `alignment_vertical`: `int enum(Begin,Center,End)` = `1`

**Enums:**
- `StretchMode`: STRETCH_WIDTH_CONTROLS_HEIGHT=0, STRETCH_HEIGHT_CONTROLS_WIDTH=1, STRETCH_FIT=2, STRETCH_COVER=3
- `AlignmentMode`: ALIGNMENT_BEGIN=0, ALIGNMENT_CENTER=1, ALIGNMENT_END=2

## `BaseButton` : `Control` `[instantiable]`

**Properties:**
- `disabled`: `bool`
- `toggle_mode`: `bool`
- `button_pressed`: `bool`
- `action_mode`: `int enum(Button Press,Button Release)`
- `button_mask`: `int flags(Mouse Left,Mouse Right,Mouse Middle)`
- `keep_pressed_outside`: `bool`
- `button_group`: `ButtonGroup`
- `shortcut`: `Shortcut`
- `shortcut_feedback`: `bool`
- `shortcut_in_tooltip`: `bool`

**Enums:**
- `DrawMode`: DRAW_NORMAL=0, DRAW_PRESSED=1, DRAW_HOVER=2, DRAW_DISABLED=3, DRAW_HOVER_PRESSED=4
- `ActionMode`: ACTION_MODE_BUTTON_PRESS=0, ACTION_MODE_BUTTON_RELEASE=1

**Signals:** `pressed()`, `button_up()`, `button_down()`, `toggled(toggled_on: bool)`

## `BoxContainer` : `Container` `[instantiable]`

**Properties:**
- `alignment`: `int enum(Begin,Center,End)` = `0`
- `vertical`: `bool` = `false`
- `reverse_sort`: `bool` = `false`

**Enums:**
- `AlignmentMode`: ALIGNMENT_BEGIN=0, ALIGNMENT_CENTER=1, ALIGNMENT_END=2

## `Button` : `BaseButton` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `icon`: `Texture2D`
- `flat`: `bool` = `false`
- `alignment`: `int enum(Left,Center,Right)` = `1`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `0`
- `autowrap_mode`: `int enum(Off,Arbitrary,Word,Word (Smart))` = `0`
- `autowrap_trim_flags`: `int flags(Trim Spaces After Break:64,Trim Spaces Before Break:128)` = `128`
- `clip_text`: `bool` = `false`
- `icon_alignment`: `int enum(Left,Center,Right)` = `0`
- `vertical_icon_alignment`: `int enum(Top,Center,Bottom)` = `1`
- `expand_icon`: `bool` = `false`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`

## `CenterContainer` : `Container` `[instantiable]`

**Properties:**
- `use_top_left`: `bool` = `false`

## `CheckBox` : `Button` `[instantiable]`

## `CheckButton` : `Button` `[instantiable]`

## `CodeEdit` : `TextEdit` `[instantiable]`

**Properties:**
- `symbol_lookup_on_click`: `bool` = `false`
- `symbol_tooltip_on_hover`: `bool` = `false`
- `line_folding`: `bool` = `false`
- `line_length_guidelines`: `PackedInt32Array` = `[]`
- `gutters_draw_breakpoints_gutter`: `bool` = `false`
- `gutters_draw_bookmarks`: `bool` = `false`
- `gutters_draw_executing_lines`: `bool` = `false`
- `gutters_draw_line_numbers`: `bool` = `false`
- `gutters_zero_pad_line_numbers`: `bool` = `false`
- `gutters_line_numbers_min_digits`: `int` = `3`
- `gutters_draw_fold_gutter`: `bool` = `false`
- `delimiter_strings`: `PackedStringArray` = `["' '", "\" \""]`
- `delimiter_comments`: `PackedStringArray` = `[]`
- `code_completion_enabled`: `bool` = `false`
- `code_completion_prefixes`: `PackedStringArray` = `[]`
- `indent_size`: `int` = `4`
- `indent_use_spaces`: `bool` = `false`
- `indent_automatic`: `bool` = `false`
- `indent_automatic_prefixes`: `PackedStringArray` = `[":", "{", "[", "("]`
- `auto_brace_completion_enabled`: `bool` = `false`
- `auto_brace_completion_highlight_matching`: `bool` = `false`
- `auto_brace_completion_pairs`: `Dictionary` = `{ "\"": "\"", "'": "'", "(": ")", "[": "]", "{": "}" }`

**Enums:**
- `CodeCompletionKind`: KIND_CLASS=0, KIND_FUNCTION=1, KIND_SIGNAL=2, KIND_VARIABLE=3, KIND_MEMBER=4, KIND_ENUM=5, KIND_CONSTANT=6, KIND_NODE_PATH=7, KIND_FILE_PATH=8, KIND_PLAIN_TEXT=9, KIND_KEYWORD=10
- `CodeCompletionLocation`: LOCATION_LOCAL=0, LOCATION_PARENT_MASK=256, LOCATION_OTHER_USER_CODE=512, LOCATION_OTHER=1024

**Signals:** `breakpoint_toggled(line: int)`, `code_completion_requested()`, `symbol_lookup(symbol: String, line: int, column: int)`, `symbol_validate(symbol: String)`, `symbol_hovered(symbol: String, line: int, column: int)`

## `ColorPicker` : `VBoxContainer` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `edit_alpha`: `bool` = `true`
- `edit_intensity`: `bool` = `true`
- `color_mode`: `int enum(RGB,HSV,LINEAR,OKHSL)` = `0`
- `deferred_mode`: `bool` = `false`
- `picker_shape`: `int enum(HSV Rectangle,HSV Rectangle Wheel,VHS Circle,OKHSL Circle,OK HS Rectangle:5,OK HL Rectangle,None:4)` = `0`
- `can_add_swatches`: `bool` = `true`
- `sampler_visible`: `bool` = `true`
- `color_modes_visible`: `bool` = `true`
- `sliders_visible`: `bool` = `true`
- `hex_visible`: `bool` = `true`
- `presets_visible`: `bool` = `true`

**Enums:**
- `ColorModeType`: MODE_RGB=0, MODE_HSV=1, MODE_RAW=2, MODE_LINEAR=2, MODE_OKHSL=3
- `PickerShapeType`: SHAPE_HSV_RECTANGLE=0, SHAPE_HSV_WHEEL=1, SHAPE_VHS_CIRCLE=2, SHAPE_OKHSL_CIRCLE=3, SHAPE_NONE=4, SHAPE_OK_HS_RECTANGLE=5, SHAPE_OK_HL_RECTANGLE=6

**Signals:** `color_changed(color: Color)`, `preset_added(color: Color)`, `preset_removed(color: Color)`

## `ColorPickerButton` : `Button` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(0, 0, 0, 1)`
- `edit_alpha`: `bool` = `true`
- `edit_intensity`: `bool` = `true`

**Signals:** `color_changed(color: Color)`, `popup_closed()`, `picker_created()`

## `ColorRect` : `Control` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(1, 1, 1, 1)`

## `Container` : `Control` `[instantiable]`

**Properties:**
- `accessibility_region`: `bool` = `false`

**Signals:** `pre_sort_children()`, `sort_children()`

## `Control` : `CanvasItem` `[instantiable]`

**Properties:**
- `custom_minimum_size`: `Vector2` = `Vector2(0, 0)`
- `custom_maximum_size`: `Vector2` = `Vector2(-1, -1)`
- `propagate_maximum_size`: `bool` = `false`
- `clip_contents`: `bool` = `false`
- `anchor_left`: `float` = `0.0`
- `anchor_top`: `float` = `0.0`
- `anchor_right`: `float` = `0.0`
- `anchor_bottom`: `float` = `0.0`
- `offset_left`: `float` = `0.0`
- `offset_top`: `float` = `0.0`
- `offset_right`: `float` = `0.0`
- `offset_bottom`: `float` = `0.0`
- `grow_horizontal`: `int enum(Left,Right,Both)` = `1`
- `grow_vertical`: `int enum(Top,Bottom,Both)` = `1`
- `size`: `Vector2` = `Vector2(0, 0)`
- `position`: `Vector2` = `Vector2(0, 0)`
- `rotation`: `float` = `0.0`
- `scale`: `Vector2` = `Vector2(1, 1)`
- `pivot_offset`: `Vector2` = `Vector2(0, 0)`
- `pivot_offset_ratio`: `Vector2` = `Vector2(0, 0)`
- `size_flags_horizontal`: `int flags(Fill:1,Expand:2,Shrink Center:4,Shrink End:8,Maximize:16)` = `1`
- `size_flags_vertical`: `int flags(Fill:1,Expand:2,Shrink Center:4,Shrink End:8,Maximize:16)` = `1`
- `size_flags_stretch_ratio`: `float` = `1.0`
- `offset_transform_enabled`: `bool` = `false`
- `offset_transform_position`: `Vector2` = `Vector2(0, 0)`
- `offset_transform_position_ratio`: `Vector2` = `Vector2(0, 0)`
- `offset_transform_scale`: `Vector2` = `Vector2(1, 1)`
- `offset_transform_rotation`: `float` = `0.0`
- `offset_transform_pivot`: `Vector2` = `Vector2(0, 0)`
- `offset_transform_pivot_ratio`: `Vector2` = `Vector2(0.5, 0.5)`
- `offset_transform_visual_only`: `bool` = `true`
- `localize_numeral_system`: `bool` = `true`
- `layout_direction`: `int enum(Inherited,Based on Application Locale,Left-to-Right,Right-to-Left,Based on System Locale)` = `0`
- `translation_context`: `StringName` = `&""`
- `tooltip_text`: `String` = `""`
- `tooltip_auto_translate_mode`: `int enum(Inherit,Always,Disabled)` = `0`
- `focus_neighbor_left`: `NodePath` = `NodePath("")`
- `focus_neighbor_top`: `NodePath` = `NodePath("")`
- `focus_neighbor_right`: `NodePath` = `NodePath("")`
- `focus_neighbor_bottom`: `NodePath` = `NodePath("")`
- `focus_next`: `NodePath` = `NodePath("")`
- `focus_previous`: `NodePath` = `NodePath("")`
- `focus_mode`: `int enum(None,Click,All,Accessibility)` = `0`
- `focus_behavior_recursive`: `int enum(Inherited,Disabled,Enabled)` = `0`
- `mouse_filter`: `int enum(Stop,Pass (Propagate Up),Ignore)` = `0`
- `mouse_behavior_recursive`: `int enum(Inherited,Disabled,Enabled)` = `0`
- `mouse_force_pass_scroll_events`: `bool` = `true`
- `mouse_default_cursor_shape`: `int enum(Arrow,I-Beam,Pointing Hand,Cross,Wait,Busy,Drag,Can Drop,Forbidden,Vertical Resize,Horizontal Resize,Secondary Diagonal Resize,Main Diagonal Resize,Move,Vertical Split,Horizontal Split,Help)` = `0`
- `shortcut_context`: `Node`
- `accessibility_name`: `String` = `""`
- `accessibility_description`: `String` = `""`
- `accessibility_live`: `int enum(Off,Polite,Assertive)` = `0`
- `accessibility_controls_nodes`: `Array` = `[]`
- `accessibility_described_by_nodes`: `Array` = `[]`
- `accessibility_labeled_by_nodes`: `Array` = `[]`
- `accessibility_flow_to_nodes`: `Array` = `[]`
- `theme`: `Theme`
- `theme_type_variation`: `String` = `&""`

**Enums:**
- `FocusMode`: FOCUS_NONE=0, FOCUS_CLICK=1, FOCUS_ALL=2, FOCUS_ACCESSIBILITY=3
- `FocusBehaviorRecursive`: FOCUS_BEHAVIOR_INHERITED=0, FOCUS_BEHAVIOR_DISABLED=1, FOCUS_BEHAVIOR_ENABLED=2
- `MouseBehaviorRecursive`: MOUSE_BEHAVIOR_INHERITED=0, MOUSE_BEHAVIOR_DISABLED=1, MOUSE_BEHAVIOR_ENABLED=2
- `CursorShape`: CURSOR_ARROW=0, CURSOR_IBEAM=1, CURSOR_POINTING_HAND=2, CURSOR_CROSS=3, CURSOR_WAIT=4, CURSOR_BUSY=5, CURSOR_DRAG=6, CURSOR_CAN_DROP=7, CURSOR_FORBIDDEN=8, CURSOR_VSIZE=9, CURSOR_HSIZE=10, CURSOR_BDIAGSIZE=11, CURSOR_FDIAGSIZE=12, CURSOR_MOVE=13, CURSOR_VSPLIT=14, CURSOR_HSPLIT=15, CURSOR_HELP=16
- `LayoutPreset`: PRESET_TOP_LEFT=0, PRESET_TOP_RIGHT=1, PRESET_BOTTOM_LEFT=2, PRESET_BOTTOM_RIGHT=3, PRESET_CENTER_LEFT=4, PRESET_CENTER_TOP=5, PRESET_CENTER_RIGHT=6, PRESET_CENTER_BOTTOM=7, PRESET_CENTER=8, PRESET_LEFT_WIDE=9, PRESET_TOP_WIDE=10, PRESET_RIGHT_WIDE=11, PRESET_BOTTOM_WIDE=12, PRESET_VCENTER_WIDE=13, PRESET_HCENTER_WIDE=14, PRESET_FULL_RECT=15
- `LayoutPresetMode`: PRESET_MODE_MINSIZE=0, PRESET_MODE_KEEP_WIDTH=1, PRESET_MODE_KEEP_HEIGHT=2, PRESET_MODE_KEEP_SIZE=3
- `SizeFlags`: SIZE_SHRINK_BEGIN=0, SIZE_FILL=1, SIZE_EXPAND=2, SIZE_EXPAND_FILL=3, SIZE_SHRINK_CENTER=4, SIZE_SHRINK_END=8, SIZE_MAXIMIZE=16
- `MouseFilter`: MOUSE_FILTER_STOP=0, MOUSE_FILTER_PASS=1, MOUSE_FILTER_IGNORE=2
- `GrowDirection`: GROW_DIRECTION_BEGIN=0, GROW_DIRECTION_END=1, GROW_DIRECTION_BOTH=2
- `Anchor`: ANCHOR_BEGIN=0, ANCHOR_END=1
- `LayoutDirection`: LAYOUT_DIRECTION_INHERITED=0, LAYOUT_DIRECTION_APPLICATION_LOCALE=1, LAYOUT_DIRECTION_LTR=2, LAYOUT_DIRECTION_RTL=3, LAYOUT_DIRECTION_SYSTEM_LOCALE=4, LAYOUT_DIRECTION_MAX=5, LAYOUT_DIRECTION_LOCALE=1
- `TextDirection`: TEXT_DIRECTION_INHERITED=3, TEXT_DIRECTION_AUTO=0, TEXT_DIRECTION_LTR=1, TEXT_DIRECTION_RTL=2

**Signals:** `resized()`, `_layout_pending_finished()`, `gui_input(event: InputEvent)`, `mouse_entered()`, `mouse_exited()`, `focus_entered()`, `focus_exited()`, `size_flags_changed()`, `maximum_size_changed()`, `minimum_size_changed()`, `_desired_size_changed()`, `theme_changed()`

## `FlowContainer` : `Container` `[instantiable]`

**Properties:**
- `alignment`: `int enum(Begin,Center,End)` = `0`
- `last_wrap_alignment`: `int enum(Inherit,Begin,Center,End)` = `0`
- `vertical`: `bool` = `false`
- `reverse_fill`: `bool` = `false`

**Enums:**
- `AlignmentMode`: ALIGNMENT_BEGIN=0, ALIGNMENT_CENTER=1, ALIGNMENT_END=2
- `LastWrapAlignmentMode`: LAST_WRAP_ALIGNMENT_INHERIT=0, LAST_WRAP_ALIGNMENT_BEGIN=1, LAST_WRAP_ALIGNMENT_CENTER=2, LAST_WRAP_ALIGNMENT_END=3

## `FoldableContainer` : `Container` `[instantiable]`

**Properties:**
- `folded`: `bool` = `false`
- `title`: `String` = `""`
- `title_alignment`: `int enum(Left,Center,Right)` = `0`
- `title_position`: `int enum(Top,Bottom)` = `0`
- `title_text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis,Word Ellipsis)` = `0`
- `foldable_group`: `FoldableGroup`
- `title_text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`

**Enums:**
- `TitlePosition`: POSITION_TOP=0, POSITION_BOTTOM=1

**Signals:** `folding_changed(is_folded: bool)`

## `GraphEdit` : `Control` `[instantiable]`

**Properties:**
- `scroll_offset`: `Vector2` = `Vector2(0, 0)`
- `show_grid`: `bool` = `true`
- `grid_pattern`: `int enum(Lines,Dots)` = `0`
- `snapping_enabled`: `bool` = `true`
- `snapping_distance`: `int` = `20`
- `panning_scheme`: `int enum(Scroll Zooms,Scroll Pans)` = `0`
- `right_disconnects`: `bool` = `false`
- `type_names`: `Dictionary` = `{}`
- `connection_lines_curvature`: `float` = `0.5`
- `connection_lines_thickness`: `float` = `4.0`
- `connection_lines_antialiased`: `bool` = `true`
- `connections`: `Array` = `[]`
- `zoom`: `float` = `1.0`
- `zoom_min`: `float` = `0.23256795`
- `zoom_max`: `float` = `2.0736003`
- `zoom_step`: `float` = `1.2`
- `minimap_enabled`: `bool` = `true`
- `minimap_size`: `Vector2` = `Vector2(240, 160)`
- `minimap_opacity`: `float` = `0.65`
- `show_menu`: `bool` = `true`
- `show_zoom_label`: `bool` = `false`
- `show_zoom_buttons`: `bool` = `true`
- `show_grid_buttons`: `bool` = `true`
- `show_minimap_button`: `bool` = `true`
- `show_arrange_button`: `bool` = `true`

**Enums:**
- `PanningScheme`: SCROLL_ZOOMS=0, SCROLL_PANS=1
- `GridPattern`: GRID_PATTERN_LINES=0, GRID_PATTERN_DOTS=1

**Signals:** `connection_request(from_node: StringName, from_port: int, to_node: StringName, to_port: int)`, `disconnection_request(from_node: StringName, from_port: int, to_node: StringName, to_port: int)`, `connection_to_empty(from_node: StringName, from_port: int, release_position: Vector2)`, `connection_from_empty(to_node: StringName, to_port: int, release_position: Vector2)`, `connection_drag_started(from_node: StringName, from_port: int, is_output: bool)`, `connection_drag_ended()`, `copy_nodes_request()`, `cut_nodes_request()`, `paste_nodes_request()`, `duplicate_nodes_request()`, `delete_nodes_request(nodes: Array)`, `node_selected(node: Node)`, `node_deselected(node: Node)`, `frame_rect_changed(frame: GraphFrame, new_rect: Rect2)`, `popup_request(at_position: Vector2)`, `begin_node_move()`, `end_node_move()`, `graph_elements_linked_to_frame_request(elements: Array, frame: StringName)`, `scroll_offset_changed(offset: Vector2)`

## `GraphElement` : `Container` `[instantiable]`

**Properties:**
- `position_offset`: `Vector2` = `Vector2(0, 0)`
- `resizable`: `bool` = `false`
- `draggable`: `bool` = `true`
- `selectable`: `bool` = `true`
- `selected`: `bool` = `false`
- `scaling_menus`: `bool` = `false`

**Signals:** `node_selected()`, `node_deselected()`, `raise_request()`, `delete_request()`, `resize_request(new_size: Vector2)`, `resize_end(new_size: Vector2)`, `dragged(from: Vector2, to: Vector2)`, `position_offset_changed()`

## `GraphFrame` : `GraphElement` `[instantiable]`

**Properties:**
- `title`: `String` = `""`
- `autoshrink_enabled`: `bool` = `true`
- `autoshrink_margin`: `int` = `40`
- `drag_margin`: `int` = `16`
- `tint_color_enabled`: `bool` = `false`
- `tint_color`: `Color` = `Color(0.3, 0.3, 0.3, 0.75)`

**Signals:** `autoshrink_changed()`

## `GraphNode` : `GraphElement` `[instantiable]`

**Properties:**
- `title`: `String` = `""`
- `ignore_invalid_connection_type`: `bool` = `false`
- `slots_focus_mode`: `int enum(Click:1,All:2,Accessibility:3)` = `3`

**Signals:** `slot_updated(slot_index: int)`, `slot_sizes_changed()`

## `GridContainer` : `Container` `[instantiable]`

**Properties:**
- `columns`: `int` = `1`

## `HBoxContainer` : `BoxContainer` `[instantiable]`

## `HFlowContainer` : `FlowContainer` `[instantiable]`

## `HScrollBar` : `ScrollBar` `[instantiable]`

## `HSeparator` : `Separator` `[instantiable]`

## `HSlider` : `Slider` `[instantiable]`

## `HSplitContainer` : `SplitContainer` `[instantiable]`

## `ItemList` : `Control` `[instantiable]`

**Properties:**
- `select_mode`: `int enum(Single,Multi,Toggle)` = `0`
- `allow_reselect`: `bool` = `false`
- `allow_rmb_select`: `bool` = `false`
- `allow_search`: `bool` = `true`
- `max_text_lines`: `int` = `1`
- `auto_width`: `bool` = `false`
- `auto_height`: `bool` = `false`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `3`
- `wraparound_items`: `bool` = `true`
- `scroll_hint_mode`: `int enum(Disabled,Both,Top,Bottom)` = `0`
- `tile_scroll_hint`: `bool` = `false`
- `item_count`: `int` = `0`
- `max_columns`: `int` = `1`
- `same_column_width`: `bool` = `false`
- `fixed_column_width`: `int` = `0`
- `icon_mode`: `int enum(Top,Left)` = `1`
- `icon_scale`: `float` = `1.0`
- `fixed_icon_size`: `Vector2i` = `Vector2i(0, 0)`

**Enums:**
- `IconMode`: ICON_MODE_TOP=0, ICON_MODE_LEFT=1
- `SelectMode`: SELECT_SINGLE=0, SELECT_MULTI=1, SELECT_TOGGLE=2
- `ScrollHintMode`: SCROLL_HINT_MODE_DISABLED=0, SCROLL_HINT_MODE_BOTH=1, SCROLL_HINT_MODE_TOP=2, SCROLL_HINT_MODE_BOTTOM=3

**Signals:** `item_selected(index: int)`, `empty_clicked(at_position: Vector2, mouse_button_index: int)`, `item_clicked(index: int, at_position: Vector2, mouse_button_index: int)`, `multi_selected(index: int, selected: bool)`, `item_activated(index: int)`

## `Label` : `Control` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `label_settings`: `LabelSettings`
- `horizontal_alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `vertical_alignment`: `int enum(Top,Center,Bottom,Fill)` = `0`
- `autowrap_mode`: `int enum(Off,Arbitrary,Word,Word (Smart))` = `0`
- `autowrap_trim_flags`: `int flags(Trim Spaces After Break:64,Trim Spaces Before Break:128)` = `192`
- `justification_flags`: `int flags(Kashida Justification:1,Word Justification:2,Justify Only After Last Tab:8,Skip Last Line:32,Skip Last Line With Visible Characters:64,Do Not Skip Single Line:128)` = `163`
- `paragraph_separator`: `String` = `"\\n"`
- `clip_text`: `bool` = `false`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `0`
- `ellipsis_char`: `String` = `"…"`
- `uppercase`: `bool` = `false`
- `tab_stops`: `PackedFloat32Array` = `PackedFloat32Array()`
- `resize_font_to_fit`: `bool` = `false`
- `minimum_font_size`: `int` = `10`
- `maximum_font_size`: `int` = `60`
- `lines_skipped`: `int` = `0`
- `max_lines_visible`: `int` = `-1`
- `visible_characters`: `int` = `-1`
- `visible_characters_behavior`: `int enum(Characters Before Shaping,Characters After Shaping,Glyphs (Layout Direction),Glyphs (Left-to-Right),Glyphs (Right-to-Left))` = `0`
- `visible_ratio`: `float` = `1.0`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

## `LineEdit` : `Control` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `placeholder_text`: `String` = `""`
- `alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `max_length`: `int` = `0`
- `editable`: `bool` = `true`
- `keep_editing_on_text_submit`: `bool` = `false`
- `expand_to_text_length`: `bool` = `false`
- `context_menu_enabled`: `bool` = `true`
- `emoji_menu_enabled`: `bool` = `true`
- `backspace_deletes_composite_character_enabled`: `bool` = `false`
- `clear_button_enabled`: `bool` = `false`
- `shortcut_keys_enabled`: `bool` = `true`
- `middle_mouse_paste_enabled`: `bool` = `true`
- `selecting_enabled`: `bool` = `true`
- `deselect_on_focus_loss_enabled`: `bool` = `true`
- `drag_and_drop_selection_enabled`: `bool` = `true`
- `flat`: `bool` = `false`
- `draw_control_chars`: `bool` = `false`
- `select_all_on_focus`: `bool` = `false`
- `virtual_keyboard_enabled`: `bool` = `true`
- `virtual_keyboard_show_on_focus`: `bool` = `true`
- `virtual_keyboard_type`: `int enum(Default,Multiline,Number,Decimal,Phone,Email,Password,URL)` = `0`
- `caret_blink`: `bool` = `false`
- `caret_blink_interval`: `float` = `0.65`
- `caret_column`: `int` = `0`
- `caret_force_displayed`: `bool` = `false`
- `caret_mid_grapheme`: `bool` = `false`
- `secret`: `bool` = `false`
- `secret_character`: `String` = `"•"`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`
- `right_icon`: `Texture2D`
- `icon_expand_mode`: `int enum(Original,Fit to Text,Fit to LineEdit)` = `0`
- `right_icon_scale`: `float` = `1.0`

**Enums:**
- `MenuItems`: MENU_CUT=0, MENU_COPY=1, MENU_PASTE=2, MENU_CLEAR=3, MENU_SELECT_ALL=4, MENU_UNDO=5, MENU_REDO=6, MENU_SUBMENU_TEXT_DIR=7, MENU_DIR_INHERITED=8, MENU_DIR_AUTO=9, MENU_DIR_LTR=10, MENU_DIR_RTL=11, MENU_DISPLAY_UCC=12, MENU_SUBMENU_INSERT_UCC=13, MENU_INSERT_LRM=14, MENU_INSERT_RLM=15, MENU_INSERT_LRE=16, MENU_INSERT_RLE=17, MENU_INSERT_LRO=18, MENU_INSERT_RLO=19, MENU_INSERT_PDF=20, MENU_INSERT_ALM=21, MENU_INSERT_LRI=22, MENU_INSERT_RLI=23, MENU_INSERT_FSI=24, MENU_INSERT_PDI=25, MENU_INSERT_ZWJ=26, MENU_INSERT_ZWNJ=27, MENU_INSERT_WJ=28, MENU_INSERT_SHY=29, MENU_EMOJI_AND_SYMBOL=30, MENU_MAX=31
- `VirtualKeyboardType`: KEYBOARD_TYPE_DEFAULT=0, KEYBOARD_TYPE_MULTILINE=1, KEYBOARD_TYPE_NUMBER=2, KEYBOARD_TYPE_NUMBER_DECIMAL=3, KEYBOARD_TYPE_PHONE=4, KEYBOARD_TYPE_EMAIL_ADDRESS=5, KEYBOARD_TYPE_PASSWORD=6, KEYBOARD_TYPE_URL=7
- `ExpandMode`: EXPAND_MODE_ORIGINAL_SIZE=0, EXPAND_MODE_FIT_TO_TEXT=1, EXPAND_MODE_FIT_TO_LINE_EDIT=2

**Signals:** `text_changed(new_text: String)`, `text_change_rejected(rejected_substring: String)`, `text_submitted(new_text: String)`, `editing_toggled(toggled_on: bool)`

## `LinkButton` : `BaseButton` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `underline`: `int enum(Always,On Hover,Never)` = `0`
- `uri`: `String` = `""`
- `text_overrun_behavior`: `int enum(Trim Nothing,Trim Characters,Trim Words,Ellipsis (6+ Characters),Word Ellipsis (6+ Characters),Ellipsis (Always),Word Ellipsis (Always))` = `0`
- `ellipsis_char`: `String` = `"…"`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

**Enums:**
- `UnderlineMode`: UNDERLINE_MODE_ALWAYS=0, UNDERLINE_MODE_ON_HOVER=1, UNDERLINE_MODE_NEVER=2

## `MarginContainer` : `Container` `[instantiable]`

## `MenuBar` : `Control` `[instantiable]`

**Properties:**
- `flat`: `bool` = `false`
- `start_index`: `int` = `-1`
- `switch_on_hover`: `bool` = `true`
- `prefer_global_menu`: `bool` = `true`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`

## `MenuButton` : `Button` `[instantiable]`

**Properties:**
- `switch_on_hover`: `bool` = `false`
- `item_count`: `int` = `0`

**Signals:** `about_to_popup()`

## `NinePatchRect` : `Control` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `draw_center`: `bool` = `true`
- `region_rect`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `patch_margin_left`: `int` = `0`
- `patch_margin_top`: `int` = `0`
- `patch_margin_right`: `int` = `0`
- `patch_margin_bottom`: `int` = `0`
- `axis_stretch_horizontal`: `int enum(Stretch,Tile,Tile Fit)` = `0`
- `axis_stretch_vertical`: `int enum(Stretch,Tile,Tile Fit)` = `0`

**Enums:**
- `AxisStretchMode`: AXIS_STRETCH_MODE_STRETCH=0, AXIS_STRETCH_MODE_TILE=1, AXIS_STRETCH_MODE_TILE_FIT=2

**Signals:** `texture_changed()`

## `OptionButton` : `Button` `[instantiable]`

**Properties:**
- `selected`: `int` = `-1`
- `fit_to_longest_item`: `bool` = `true`
- `allow_reselect`: `bool` = `false`
- `search_bar_enabled`: `bool` = `false`
- `search_bar_min_item_count`: `int` = `0`
- `search_bar_fuzzy_search_enabled`: `bool` = `true`
- `search_bar_fuzzy_search_max_misses`: `int` = `2`
- `item_count`: `int` = `0`

**Signals:** `item_selected(index: int)`, `item_focused(index: int)`

## `Panel` : `Control` `[instantiable]`

## `PanelContainer` : `Container` `[instantiable]`

## `ProgressBar` : `Range` `[instantiable]`

**Properties:**
- `fill_mode`: `int enum(Begin to End,End to Begin,Top to Bottom,Bottom to Top)` = `0`
- `show_percentage`: `bool` = `true`
- `indeterminate`: `bool` = `false`
- `editor_preview_indeterminate`: `bool`

**Enums:**
- `FillMode`: FILL_BEGIN_TO_END=0, FILL_END_TO_BEGIN=1, FILL_TOP_TO_BOTTOM=2, FILL_BOTTOM_TO_TOP=3

## `Range` : `Control` `[instantiable]`

**Properties:**
- `min_value`: `float`
- `max_value`: `float`
- `step`: `float`
- `page`: `float`
- `value`: `float`
- `exp_edit`: `bool`
- `rounded`: `bool`
- `allow_greater`: `bool`
- `allow_lesser`: `bool`

**Signals:** `value_changed(value: float)`, `changed()`

## `ReferenceRect` : `Control` `[instantiable]`

**Properties:**
- `border_color`: `Color` = `Color(1, 0, 0, 1)`
- `border_width`: `float` = `1.0`
- `editor_only`: `bool` = `true`

## `RichTextLabel` : `Control` `[instantiable]`

**Properties:**
- `resource_access_flags`: `int flags(Resources:1,User Data:2,File System:4,Named Pipes:8,Network Shares:16)` = `3`
- `bbcode_enabled`: `bool` = `false`
- `text`: `String` = `""`
- `fit_content`: `bool` = `false`
- `scroll_active`: `bool` = `true`
- `scroll_following`: `bool` = `false`
- `scroll_following_visible_characters`: `bool` = `false`
- `autowrap_mode`: `int enum(Off,Arbitrary,Word,Word (Smart))` = `3`
- `autowrap_trim_flags`: `int flags(Trim Spaces After Break:64,Trim Spaces Before Break:128)` = `192`
- `tab_size`: `int` = `4`
- `context_menu_enabled`: `bool` = `false`
- `shortcut_keys_enabled`: `bool` = `true`
- `horizontal_alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `vertical_alignment`: `int enum(Top,Center,Bottom,Fill)` = `0`
- `justification_flags`: `int flags(Kashida Justification:1,Word Justification:2,Justify Only After Last Tab:8,Skip Last Line:32,Skip Last Line With Visible Characters:64,Do Not Skip Single Line:128)` = `163`
- `tab_stops`: `PackedFloat32Array` = `PackedFloat32Array()`
- `custom_effects`: `Array` = `[]`
- `meta_underlined`: `bool` = `true`
- `hint_underlined`: `bool` = `true`
- `threaded`: `bool` = `false`
- `progress_bar_delay`: `int` = `1000`
- `selection_enabled`: `bool` = `false`
- `deselect_on_focus_loss_enabled`: `bool` = `true`
- `drag_and_drop_selection_enabled`: `bool` = `true`
- `resize_font_to_fit`: `bool` = `false`
- `minimum_font_size`: `int` = `10`
- `maximum_font_size`: `int` = `60`
- `visible_characters`: `int` = `-1`
- `visible_characters_behavior`: `int enum(Characters Before Shaping,Characters After Shaping,Glyphs (Layout Direction),Glyphs (Left-to-Right),Glyphs (Right-to-Left))` = `0`
- `visible_ratio`: `float` = `1.0`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

**Enums:**
- `ListType`: LIST_NUMBERS=0, LIST_LETTERS=1, LIST_ROMAN=2, LIST_DOTS=3
- `MenuItems`: MENU_COPY=0, MENU_SELECT_ALL=1, MENU_MAX=2
- `MetaUnderline`: META_UNDERLINE_NEVER=0, META_UNDERLINE_ALWAYS=1, META_UNDERLINE_ON_HOVER=2
- `ImageUpdateMask`: UPDATE_TEXTURE=1, UPDATE_SIZE=2, UPDATE_COLOR=4, UPDATE_ALIGNMENT=8, UPDATE_REGION=16, UPDATE_PAD=32, UPDATE_TOOLTIP=64, UPDATE_WIDTH_UNIT=128
- `ResourceAccessFlag`: RESOURCE_ACCESS_RESOURCES=1, RESOURCE_ACCESS_USERDATA=2, RESOURCE_ACCESS_FILESYSTEM=4, RESOURCE_ACCESS_PIPE=8, RESOURCE_ACCESS_NETWORK=16
- `ImageUnit`: IMAGE_UNIT_PIXEL=0, IMAGE_UNIT_PERCENT=1, IMAGE_UNIT_EM=2

**Signals:** `meta_clicked(meta: Nil)`, `meta_hover_started(meta: Nil)`, `meta_hover_ended(meta: Nil)`, `finished()`

## `ScrollBar` : `Range` `[abstract/singleton]`

**Properties:**
- `custom_step`: `float`

**Signals:** `scrolling()`

## `ScrollContainer` : `Container` `[instantiable]`

**Properties:**
- `follow_focus`: `bool` = `false`
- `draw_focus_border`: `bool` = `false`
- `scroll_horizontal`: `int` = `0`
- `scroll_vertical`: `int` = `0`
- `scroll_horizontal_custom_step`: `float` = `-1.0`
- `scroll_vertical_custom_step`: `float` = `-1.0`
- `horizontal_scroll_mode`: `int enum(Disabled,Auto,Always Show,Never Show,Reserve,Maximize First)` = `1`
- `vertical_scroll_mode`: `int enum(Disabled,Auto,Always Show,Never Show,Reserve,Maximize First)` = `1`
- `scroll_horizontal_by_default`: `bool` = `false`
- `scroll_deadzone`: `int` = `0`
- `scroll_hint_mode`: `int enum(Disabled,All,Top and Left,Bottom and Right,Top and Bottom,Left and Right,Top,Bottom,Left,Right)` = `0`
- `tile_scroll_hint`: `bool` = `false`

**Enums:**
- `ScrollMode`: SCROLL_MODE_DISABLED=0, SCROLL_MODE_AUTO=1, SCROLL_MODE_SHOW_ALWAYS=2, SCROLL_MODE_SHOW_NEVER=3, SCROLL_MODE_RESERVE=4, SCROLL_MODE_MAXIMIZE_FIRST=5
- `ScrollHintMode`: SCROLL_HINT_MODE_DISABLED=0, SCROLL_HINT_MODE_ALL=1, SCROLL_HINT_MODE_TOP_AND_LEFT=2, SCROLL_HINT_MODE_BOTTOM_AND_RIGHT=3, SCROLL_HINT_MODE_TOP_AND_BOTTOM=4, SCROLL_HINT_MODE_LEFT_AND_RIGHT=5, SCROLL_HINT_MODE_TOP=6, SCROLL_HINT_MODE_BOTTOM=7, SCROLL_HINT_MODE_LEFT=8, SCROLL_HINT_MODE_RIGHT=9

**Signals:** `scroll_started()`, `scroll_ended()`

## `Separator` : `Control` `[abstract/singleton]`

## `Slider` : `Range` `[abstract/singleton]`

**Properties:**
- `editable`: `bool`
- `scrollable`: `bool`
- `tick_count`: `int`
- `ticks_on_borders`: `bool`
- `ticks_position`: `int`

**Enums:**
- `TickPosition`: TICK_POSITION_BOTTOM_RIGHT=0, TICK_POSITION_TOP_LEFT=1, TICK_POSITION_BOTH=2, TICK_POSITION_CENTER=3

**Signals:** `drag_started()`, `drag_ended(value_changed: bool)`

## `SpinBox` : `Range` `[instantiable]`

**Properties:**
- `alignment`: `int enum(Left,Center,Right,Fill)` = `0`
- `editable`: `bool` = `true`
- `update_on_text_changed`: `bool` = `false`
- `custom_arrow_step`: `float` = `0.0`
- `custom_arrow_round`: `bool` = `false`
- `select_all_on_focus`: `bool` = `false`
- `format`: `String` = `""`
- `plural_format`: `String`
- `format_auto_translate_mode`: `int enum(Inherit,Always,Disabled)` = `2`
- `prefix`: `String` = `""`
- `suffix`: `String` = `""`

## `SplitContainer` : `Container` `[instantiable]`

**Properties:**
- `split_offsets`: `PackedInt32Array` = `PackedInt32Array(0)`
- `collapsed`: `bool` = `false`
- `dragging_enabled`: `bool` = `true`
- `dragger_visibility`: `int enum(Visible,Hidden,Hidden and Collapsed)` = `0`
- `vertical`: `bool` = `false`
- `touch_dragger_enabled`: `bool` = `false`
- `drag_nested_intersections`: `bool` = `false`
- `drag_area_margin_begin`: `int` = `0`
- `drag_area_margin_end`: `int` = `0`
- `drag_area_offset`: `int` = `0`
- `drag_area_highlight_in_editor`: `bool` = `false`
- `split_offset`: `int` = `0`

**Enums:**
- `DraggerVisibility`: DRAGGER_VISIBLE=0, DRAGGER_HIDDEN=1, DRAGGER_HIDDEN_COLLAPSED=2

**Signals:** `dragged(offset: int)`, `drag_started()`, `drag_ended()`

## `SubViewportContainer` : `Container` `[instantiable]`

**Properties:**
- `stretch`: `bool` = `false`
- `stretch_shrink`: `int` = `1`
- `mouse_target`: `bool` = `false`

## `TabBar` : `Control` `[instantiable]`

**Properties:**
- `current_tab`: `int` = `-1`
- `tab_alignment`: `int enum(Left,Center,Right)` = `0`
- `tab_sizing`: `int enum(Fit Content,Uniform,Justify,Expand)` = `0`
- `clip_tabs`: `bool` = `true`
- `close_with_middle_mouse`: `bool` = `true`
- `tab_close_display_policy`: `int enum(Show Never,Show Active Only,Show Always)` = `0`
- `max_tab_width`: `int` = `0`
- `scrolling_enabled`: `bool` = `true`
- `drag_to_rearrange_enabled`: `bool` = `false`
- `switch_on_drag_hover`: `bool` = `true`
- `tabs_rearrange_group`: `int` = `-1`
- `scroll_to_selected`: `bool` = `true`
- `select_with_rmb`: `bool` = `false`
- `deselect_enabled`: `bool` = `false`
- `tab_count`: `int` = `0`

**Enums:**
- `AlignmentMode`: ALIGNMENT_LEFT=0, ALIGNMENT_CENTER=1, ALIGNMENT_RIGHT=2, ALIGNMENT_MAX=3
- `SizingMode`: TAB_SIZING_FIT_CONTENT=0, TAB_SIZING_UNIFORM=1, TAB_SIZING_JUSTIFY=2, TAB_SIZING_EXPAND=3, TAB_SIZING_MAX=4
- `CloseButtonDisplayPolicy`: CLOSE_BUTTON_SHOW_NEVER=0, CLOSE_BUTTON_SHOW_ACTIVE_ONLY=1, CLOSE_BUTTON_SHOW_ALWAYS=2, CLOSE_BUTTON_MAX=3

**Signals:** `tab_selected(tab: int)`, `tab_changed(tab: int)`, `tab_clicked(tab: int)`, `tab_rmb_clicked(tab: int)`, `tab_close_pressed(tab: int)`, `tab_button_pressed(tab: int)`, `tab_hovered(tab: int)`, `active_tab_rearranged(idx_to: int)`

## `TabContainer` : `Container` `[instantiable]`

**Properties:**
- `tab_alignment`: `int enum(Left,Center,Right)` = `0`
- `tab_sizing`: `int enum(Fit Content,Uniform,Justify,Expand)` = `0`
- `current_tab`: `int` = `-1`
- `tabs_position`: `int enum(Top,Bottom)` = `0`
- `clip_tabs`: `bool` = `true`
- `tabs_visible`: `bool` = `true`
- `switch_on_drag_hover`: `bool` = `true`
- `drag_to_rearrange_enabled`: `bool` = `false`
- `tabs_rearrange_group`: `int` = `-1`
- `use_hidden_tabs_for_min_size`: `bool` = `false`
- `tab_focus_mode`: `int enum(None,Click,All)` = `2`
- `deselect_enabled`: `bool` = `false`

**Enums:**
- `TabPosition`: POSITION_TOP=0, POSITION_BOTTOM=1, POSITION_MAX=2

**Signals:** `active_tab_rearranged(idx_to: int)`, `tab_changed(tab: int)`, `tab_clicked(tab: int)`, `tab_hovered(tab: int)`, `tab_selected(tab: int)`, `tab_button_pressed(tab: int)`, `pre_popup_pressed()`

## `TextEdit` : `Control` `[instantiable]`

**Properties:**
- `text`: `String` = `""`
- `placeholder_text`: `String` = `""`
- `editable`: `bool` = `true`
- `context_menu_enabled`: `bool` = `true`
- `emoji_menu_enabled`: `bool` = `true`
- `backspace_deletes_composite_character_enabled`: `bool` = `false`
- `shortcut_keys_enabled`: `bool` = `true`
- `selecting_enabled`: `bool` = `true`
- `deselect_on_focus_loss_enabled`: `bool` = `true`
- `drag_and_drop_selection_enabled`: `bool` = `true`
- `middle_mouse_paste_enabled`: `bool` = `true`
- `empty_selection_clipboard_enabled`: `bool` = `true`
- `wrap_mode`: `int enum(None,Boundary)` = `0`
- `autowrap_mode`: `int enum(Arbitrary:1,Word:2,Word (Smart):3)` = `3`
- `indent_wrapped_lines`: `bool` = `false`
- `tab_input_mode`: `bool` = `true`
- `selection_handle_enabled`: `bool` = `true`
- `virtual_keyboard_enabled`: `bool` = `true`
- `virtual_keyboard_show_on_focus`: `bool` = `true`
- `scroll_smooth`: `bool` = `false`
- `scroll_v_scroll_speed`: `float` = `80.0`
- `scroll_past_end_of_file`: `bool` = `false`
- `scroll_vertical`: `float` = `0.0`
- `scroll_horizontal`: `int` = `0`
- `scroll_fit_content_height`: `bool` = `false`
- `scroll_fit_content_width`: `bool` = `false`
- `minimap_draw`: `bool` = `false`
- `minimap_width`: `int` = `80`
- `caret_type`: `int enum(Line,Block)` = `0`
- `caret_blink`: `bool` = `false`
- `caret_blink_interval`: `float` = `0.65`
- `caret_draw_when_editable_disabled`: `bool` = `false`
- `caret_move_on_right_click`: `bool` = `true`
- `caret_mid_grapheme`: `bool` = `false`
- `caret_multiple`: `bool` = `true`
- `use_default_word_separators`: `bool` = `true`
- `use_custom_word_separators`: `bool` = `false`
- `custom_word_separators`: `String` = `""`
- `syntax_highlighter`: `SyntaxHighlighter`
- `highlight_all_occurrences`: `bool` = `false`
- `highlight_current_line`: `bool` = `false`
- `draw_control_chars`: `bool` = `false`
- `draw_tabs`: `bool` = `false`
- `draw_spaces`: `bool` = `false`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left,Inherited)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

**Enums:**
- `MenuItems`: MENU_CUT=0, MENU_COPY=1, MENU_PASTE=2, MENU_CLEAR=3, MENU_SELECT_ALL=4, MENU_UNDO=5, MENU_REDO=6, MENU_SUBMENU_TEXT_DIR=7, MENU_DIR_INHERITED=8, MENU_DIR_AUTO=9, MENU_DIR_LTR=10, MENU_DIR_RTL=11, MENU_DISPLAY_UCC=12, MENU_SUBMENU_INSERT_UCC=13, MENU_INSERT_LRM=14, MENU_INSERT_RLM=15, MENU_INSERT_LRE=16, MENU_INSERT_RLE=17, MENU_INSERT_LRO=18, MENU_INSERT_RLO=19, MENU_INSERT_PDF=20, MENU_INSERT_ALM=21, MENU_INSERT_LRI=22, MENU_INSERT_RLI=23, MENU_INSERT_FSI=24, MENU_INSERT_PDI=25, MENU_INSERT_ZWJ=26, MENU_INSERT_ZWNJ=27, MENU_INSERT_WJ=28, MENU_INSERT_SHY=29, MENU_EMOJI_AND_SYMBOL=30, MENU_MAX=31
- `EditAction`: ACTION_NONE=0, ACTION_TYPING=1, ACTION_BACKSPACE=2, ACTION_DELETE=3
- `SearchFlags`: SEARCH_MATCH_CASE=1, SEARCH_WHOLE_WORDS=2, SEARCH_BACKWARDS=4
- `CaretType`: CARET_TYPE_LINE=0, CARET_TYPE_BLOCK=1
- `SelectionMode`: SELECTION_MODE_NONE=0, SELECTION_MODE_SHIFT=1, SELECTION_MODE_POINTER=2, SELECTION_MODE_WORD=3, SELECTION_MODE_LINE=4
- `LineWrappingMode`: LINE_WRAPPING_NONE=0, LINE_WRAPPING_BOUNDARY=1
- `GutterType`: GUTTER_TYPE_STRING=0, GUTTER_TYPE_ICON=1, GUTTER_TYPE_CUSTOM=2

**Signals:** `text_set()`, `text_changed()`, `lines_edited_from(from_line: int, to_line: int)`, `caret_changed()`, `gutter_clicked(line: int, gutter: int)`, `gutter_added()`, `gutter_removed()`

## `TextureButton` : `BaseButton` `[instantiable]`

**Properties:**
- `texture_normal`: `Texture2D`
- `texture_pressed`: `Texture2D`
- `texture_hover`: `Texture2D`
- `texture_disabled`: `Texture2D`
- `texture_focused`: `Texture2D`
- `texture_click_mask`: `BitMap`
- `ignore_texture_size`: `bool` = `false`
- `stretch_mode`: `int enum(Scale,Tile,Keep,Keep Centered,Keep Aspect,Keep Aspect Centered,Keep Aspect Covered)` = `2`
- `flip_h`: `bool` = `false`
- `flip_v`: `bool` = `false`

**Enums:**
- `StretchMode`: STRETCH_SCALE=0, STRETCH_TILE=1, STRETCH_KEEP=2, STRETCH_KEEP_CENTERED=3, STRETCH_KEEP_ASPECT=4, STRETCH_KEEP_ASPECT_CENTERED=5, STRETCH_KEEP_ASPECT_COVERED=6

## `TextureProgressBar` : `Range` `[instantiable]`

**Properties:**
- `fill_mode`: `int enum(Left to Right,Right to Left,Top to Bottom,Bottom to Top,Clockwise,Counter Clockwise,Bilinear (Left and Right),Bilinear (Top and Bottom),Clockwise and Counter Clockwise)` = `0`
- `radial_initial_angle`: `float` = `0.0`
- `radial_fill_degrees`: `float` = `360.0`
- `radial_center_offset`: `Vector2` = `Vector2(0, 0)`
- `nine_patch_stretch`: `bool` = `false`
- `stretch_margin_left`: `int` = `0`
- `stretch_margin_top`: `int` = `0`
- `stretch_margin_right`: `int` = `0`
- `stretch_margin_bottom`: `int` = `0`
- `texture_under`: `Texture2D`
- `texture_over`: `Texture2D`
- `texture_progress`: `Texture2D`
- `texture_progress_offset`: `Vector2` = `Vector2(0, 0)`
- `tint_under`: `Color` = `Color(1, 1, 1, 1)`
- `tint_over`: `Color` = `Color(1, 1, 1, 1)`
- `tint_progress`: `Color` = `Color(1, 1, 1, 1)`

**Enums:**
- `FillMode`: FILL_LEFT_TO_RIGHT=0, FILL_RIGHT_TO_LEFT=1, FILL_TOP_TO_BOTTOM=2, FILL_BOTTOM_TO_TOP=3, FILL_CLOCKWISE=4, FILL_COUNTER_CLOCKWISE=5, FILL_BILINEAR_LEFT_AND_RIGHT=6, FILL_BILINEAR_TOP_AND_BOTTOM=7, FILL_CLOCKWISE_AND_COUNTER_CLOCKWISE=8

## `TextureRect` : `Control` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `expand_mode`: `int enum(Keep Size,Ignore Size,Fit Width,Fit Width Proportional,Fit Height,Fit Height Proportional)` = `0`
- `stretch_mode`: `int enum(Scale,Tile,Keep,Keep Centered,Keep Aspect,Keep Aspect Centered,Keep Aspect Covered)` = `0`
- `flip_h`: `bool` = `false`
- `flip_v`: `bool` = `false`

**Enums:**
- `ExpandMode`: EXPAND_KEEP_SIZE=0, EXPAND_IGNORE_SIZE=1, EXPAND_FIT_WIDTH=2, EXPAND_FIT_WIDTH_PROPORTIONAL=3, EXPAND_FIT_HEIGHT=4, EXPAND_FIT_HEIGHT_PROPORTIONAL=5
- `StretchMode`: STRETCH_SCALE=0, STRETCH_TILE=1, STRETCH_KEEP=2, STRETCH_KEEP_CENTERED=3, STRETCH_KEEP_ASPECT=4, STRETCH_KEEP_ASPECT_CENTERED=5, STRETCH_KEEP_ASPECT_COVERED=6

## `Tree` : `Control` `[instantiable]`

**Properties:**
- `columns`: `int` = `1`
- `column_titles_visible`: `bool` = `false`
- `allow_reselect`: `bool` = `false`
- `allow_rmb_select`: `bool` = `false`
- `allow_search`: `bool` = `true`
- `hide_folding`: `bool` = `false`
- `enable_recursive_folding`: `bool` = `true`
- `enable_drag_unfolding`: `bool` = `true`
- `hide_root`: `bool` = `false`
- `drop_mode_flags`: `int flags(On Item,In Between)` = `0`
- `select_mode`: `int enum(Single,Row,Multi)` = `0`
- `auto_tooltip`: `bool` = `true`
- `scroll_horizontal_enabled`: `bool` = `true`
- `scroll_vertical_enabled`: `bool` = `true`
- `scroll_hint_mode`: `int enum(Disabled,Both,Top,Bottom)` = `0`
- `tile_scroll_hint`: `bool` = `false`

**Enums:**
- `SelectMode`: SELECT_SINGLE=0, SELECT_ROW=1, SELECT_MULTI=2
- `DropModeFlags`: DROP_MODE_DISABLED=0, DROP_MODE_ON_ITEM=1, DROP_MODE_INBETWEEN=2
- `ScrollHintMode`: SCROLL_HINT_MODE_DISABLED=0, SCROLL_HINT_MODE_BOTH=1, SCROLL_HINT_MODE_TOP=2, SCROLL_HINT_MODE_BOTTOM=3

**Signals:** `item_selected()`, `cell_selected()`, `multi_selected(item: TreeItem, column: int, selected: bool)`, `item_mouse_selected(mouse_position: Vector2, mouse_button_index: int)`, `empty_clicked(click_position: Vector2, mouse_button_index: int)`, `item_edited()`, `custom_item_clicked(mouse_button_index: int)`, `item_icon_double_clicked()`, `item_collapsed(item: TreeItem)`, `check_propagated_to_item(item: TreeItem, column: int)`, `button_clicked(item: TreeItem, column: int, id: int, mouse_button_index: int)`, `custom_popup_edited(arrow_clicked: bool)`, `item_activated()`, `column_title_clicked(column: int, mouse_button_index: int)`, `nothing_selected()`

## `VBoxContainer` : `BoxContainer` `[instantiable]`

## `VFlowContainer` : `FlowContainer` `[instantiable]`

## `VScrollBar` : `ScrollBar` `[instantiable]`

## `VSeparator` : `Separator` `[instantiable]`

## `VSlider` : `Slider` `[instantiable]`

## `VSplitContainer` : `SplitContainer` `[instantiable]`

## `VideoStreamPlayer` : `Control` `[instantiable]`

**Properties:**
- `audio_track`: `int` = `0`
- `stream`: `VideoStream`
- `volume_db`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`
- `autoplay`: `bool` = `false`
- `paused`: `bool` = `false`
- `expand`: `bool` = `false`
- `loop`: `bool` = `false`
- `buffering_msec`: `int` = `500`
- `bus`: `StringName` = `&"Master"`

**Signals:** `finished()`

## `VirtualJoystick` : `Control` `[instantiable]`

**Properties:**
- `joystick_mode`: `int enum(Fixed,Dynamic,Following)` = `0`
- `joystick_size`: `float` = `100.0`
- `tip_size`: `float` = `50.0`
- `deadzone_ratio`: `float` = `0.0`
- `clampzone_ratio`: `float` = `1.0`
- `initial_offset_ratio`: `Vector2` = `Vector2(0.5, 0.5)`
- `action_left`: `StringName` = `&"ui_left"`
- `action_right`: `StringName` = `&"ui_right"`
- `action_up`: `StringName` = `&"ui_up"`
- `action_down`: `StringName` = `&"ui_down"`
- `visibility_mode`: `int enum(Always,When Touched)` = `0`

**Enums:**
- `JoystickMode`: JOYSTICK_FIXED=0, JOYSTICK_DYNAMIC=1, JOYSTICK_FOLLOWING=2
- `VisibilityMode`: VISIBILITY_ALWAYS=0, VISIBILITY_WHEN_TOUCHED=1

**Signals:** `pressed()`, `tapped()`, `released(input_vector: Vector2)`, `flicked(input_vector: Vector2)`, `flick_canceled()`

