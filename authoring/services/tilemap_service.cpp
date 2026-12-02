/**************************************************************************/
/*  tilemap_service.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "tilemap_service.h"

#include "authoring/core/authoring_session.h"
#include "authoring/protocol/protocol_schema.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/object/class_db.h"
#include "core/templates/local_vector.h"
#include "modules/tilemap/tile_map_layer.h"
#include "modules/tilemap/tile_set.h"
#include "scene/main/node.h"
#include "scene/resources/2d/navigation_polygon.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/packed_scene.h"

#include <algorithm>

namespace TileMapServiceInternal {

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

static bool parse_vec2i(const Variant &p_val, Vector2i &r_out) {
	if (p_val.get_type() == Variant::VECTOR2I) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::VECTOR2) {
		Vector2 v = p_val;
		r_out = Vector2i((int)Math::round(v.x), (int)Math::round(v.y));
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 2) {
			r_out = Vector2i((int)arr[0], (int)arr[1]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y")) {
			r_out = Vector2i((int)d["x"], (int)d["y"]);
			return true;
		}
		if (d.has("w") && d.has("h")) {
			r_out = Vector2i((int)d["w"], (int)d["h"]);
			return true;
		}
	}
	return false;
}

static bool parse_vec2(const Variant &p_val, Vector2 &r_out) {
	if (p_val.get_type() == Variant::VECTOR2) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::VECTOR2I) {
		Vector2i v = p_val;
		r_out = Vector2(v.x, v.y);
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 2) {
			r_out = Vector2((real_t)(double)arr[0], (real_t)(double)arr[1]);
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

static bool parse_rect2i(const Variant &p_val, Rect2i &r_out) {
	if (p_val.get_type() == Variant::RECT2I) {
		r_out = p_val;
		return true;
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 4) {
			r_out = Rect2i((int)arr[0], (int)arr[1], (int)arr[2], (int)arr[3]);
			return true;
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("x") && d.has("y") && d.has("w") && d.has("h")) {
			r_out = Rect2i((int)d["x"], (int)d["y"], (int)d["w"], (int)d["h"]);
			return true;
		}
		if (d.has("x") && d.has("y") && d.has("width") && d.has("height")) {
			r_out = Rect2i((int)d["x"], (int)d["y"], (int)d["width"], (int)d["height"]);
			return true;
		}
		if (d.has("position") && d.has("size")) {
			Vector2i pos, sz;
			if (parse_vec2i(d["position"], pos) && parse_vec2i(d["size"], sz)) {
				r_out = Rect2i(pos, sz);
				return true;
			}
		}
	}
	return false;
}

static Color parse_color(const Variant &p_val, const Color &p_default = Color(0.5, 0.7, 0.3, 1.0)) {
	if (p_val.get_type() == Variant::COLOR) {
		return p_val;
	}
	if (p_val.get_type() == Variant::STRING) {
		String s = p_val;
		if (Color::html_is_valid(s)) {
			return Color::html(s);
		}
		return Color::named(s, p_default);
	}
	if (p_val.get_type() == Variant::ARRAY) {
		Array arr = p_val;
		if (arr.size() >= 3) {
			float r = (float)(double)arr[0];
			float g = (float)(double)arr[1];
			float b = (float)(double)arr[2];
			float a = arr.size() >= 4 ? (float)(double)arr[3] : 1.0f;
			return Color(r, g, b, a);
		}
	} else if (p_val.get_type() == Variant::DICTIONARY) {
		Dictionary d = p_val;
		if (d.has("r") && d.has("g") && d.has("b")) {
			return Color((float)(double)d["r"], (float)(double)d["g"], (float)(double)d["b"], d.has("a") ? (float)(double)d["a"] : 1.0f);
		}
	}
	return p_default;
}

static Array vec2i_to_array(const Vector2i &p_v) {
	Array a;
	a.push_back(p_v.x);
	a.push_back(p_v.y);
	return a;
}

static bool parse_tile_shape(const String &p_str, TileSet::TileShape &r_shape) {
	String s = p_str.to_lower().strip_edges();
	if (s == "square") {
		r_shape = TileSet::TILE_SHAPE_SQUARE;
		return true;
	} else if (s == "isometric") {
		r_shape = TileSet::TILE_SHAPE_ISOMETRIC;
		return true;
	} else if (s == "half_offset_square") {
		r_shape = TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE;
		return true;
	} else if (s == "hexagon") {
		r_shape = TileSet::TILE_SHAPE_HEXAGON;
		return true;
	}
	return false;
}

static String tile_shape_to_string(TileSet::TileShape p_shape) {
	switch (p_shape) {
		case TileSet::TILE_SHAPE_SQUARE:
			return "square";
		case TileSet::TILE_SHAPE_ISOMETRIC:
			return "isometric";
		case TileSet::TILE_SHAPE_HALF_OFFSET_SQUARE:
			return "half_offset_square";
		case TileSet::TILE_SHAPE_HEXAGON:
			return "hexagon";
	}
	return "square";
}

static bool parse_tile_layout(const String &p_str, TileSet::TileLayout &r_layout) {
	String s = p_str.to_lower().strip_edges();
	if (s == "stacked") {
		r_layout = TileSet::TILE_LAYOUT_STACKED;
		return true;
	} else if (s == "stacked_offset") {
		r_layout = TileSet::TILE_LAYOUT_STACKED_OFFSET;
		return true;
	} else if (s == "stairs_right") {
		r_layout = TileSet::TILE_LAYOUT_STAIRS_RIGHT;
		return true;
	} else if (s == "stairs_down") {
		r_layout = TileSet::TILE_LAYOUT_STAIRS_DOWN;
		return true;
	} else if (s == "diamond_right") {
		r_layout = TileSet::TILE_LAYOUT_DIAMOND_RIGHT;
		return true;
	} else if (s == "diamond_down") {
		r_layout = TileSet::TILE_LAYOUT_DIAMOND_DOWN;
		return true;
	}
	return false;
}

static bool parse_terrain_mode(const String &p_str, TileSet::TerrainMode &r_mode) {
	String s = p_str.to_lower().strip_edges();
	if (s == "match_corners_and_sides" || s == "corners_and_sides" || s == "both") {
		r_mode = TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES;
		return true;
	} else if (s == "match_corners" || s == "corners") {
		r_mode = TileSet::TERRAIN_MODE_MATCH_CORNERS;
		return true;
	} else if (s == "match_sides" || s == "sides") {
		r_mode = TileSet::TERRAIN_MODE_MATCH_SIDES;
		return true;
	}
	return false;
}

static bool parse_peering_bit(const String &p_name, TileSet::CellNeighbor &r_bit) {
	String s = p_name.to_lower().strip_edges();
	for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		if (s == String(TileSet::CELL_NEIGHBOR_ENUM_TO_TEXT[i])) {
			r_bit = TileSet::CellNeighbor(i);
			return true;
		}
	}
	// Friendly short aliases.
	if (s == "top" || s == "n") {
		r_bit = TileSet::CELL_NEIGHBOR_TOP_SIDE;
		return true;
	} else if (s == "right" || s == "e") {
		r_bit = TileSet::CELL_NEIGHBOR_RIGHT_SIDE;
		return true;
	} else if (s == "bottom" || s == "s") {
		r_bit = TileSet::CELL_NEIGHBOR_BOTTOM_SIDE;
		return true;
	} else if (s == "left" || s == "w") {
		r_bit = TileSet::CELL_NEIGHBOR_LEFT_SIDE;
		return true;
	} else if (s == "top_left" || s == "nw") {
		r_bit = TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
		return true;
	} else if (s == "top_right" || s == "ne") {
		r_bit = TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;
		return true;
	} else if (s == "bottom_right" || s == "se") {
		r_bit = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
		return true;
	} else if (s == "bottom_left" || s == "sw") {
		r_bit = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
		return true;
	}
	return false;
}

static bool parse_variant_type_name(const String &p_name, Variant::Type &r_type) {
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
	} else if (s == "vector2") {
		r_type = Variant::VECTOR2;
		return true;
	} else if (s == "vector2i") {
		r_type = Variant::VECTOR2I;
		return true;
	} else if (s == "color") {
		r_type = Variant::COLOR;
		return true;
	} else if (s == "dictionary") {
		r_type = Variant::DICTIONARY;
		return true;
	} else if (s == "array") {
		r_type = Variant::ARRAY;
		return true;
	}
	return false;
}

static bool parse_polygon_points(const Variant &p_val, Vector<Vector2> &r_points) {
	if (p_val.get_type() != Variant::ARRAY) {
		return false;
	}
	Array arr = p_val;
	r_points.clear();
	for (int i = 0; i < arr.size(); i++) {
		Vector2 pt;
		if (!parse_vec2(arr[i], pt)) {
			return false;
		}
		r_points.push_back(pt);
	}
	return r_points.size() >= 3;
}

static Ref<Texture2D> load_texture_flexible(const AuthoringContext &p_ctx, const String &p_texture_path, Ref<Image> &r_image, String &r_error) {
	String res_path = resolve_res_path(p_ctx, p_texture_path);
	String abs_path = resolve_abs_path(p_ctx, p_texture_path);

	Ref<Texture2D> tex;
	if (ResourceLoader::exists(res_path)) {
		Ref<Resource> res = ResourceLoader::load(res_path, "Texture2D");
		tex = res;
	}

	if (tex.is_valid()) {
		r_image = tex->get_image();
		if (r_image.is_valid() && r_image->is_compressed()) {
			r_image = r_image->duplicate();
			r_image->decompress();
		}
		return tex;
	}

	if (!FileAccess::exists(abs_path)) {
		r_error = vformat("Texture file not found: %s", p_texture_path);
		return Ref<Texture2D>();
	}

	Ref<Image> img = Image::load_from_file(abs_path);
	if (img.is_null() || img->is_empty()) {
		r_error = vformat("Failed to decode image from file: %s", p_texture_path);
		return Ref<Texture2D>();
	}
	if (img->is_compressed()) {
		img->decompress();
	}
	r_image = img;
	tex = ImageTexture::create_from_image(img);
	return tex;
}

static int alpha_threshold_to_min_opaque_byte(float p_alpha_threshold) {
	if (p_alpha_threshold < 0.0f) {
		return 0;
	}
	if (p_alpha_threshold >= 1.0f) {
		return 256;
	}
	int b = CLAMP((int)Math::floor(p_alpha_threshold * 255.0f), 0, 255);
	while (b <= 255 && (float(b) / 255.0f) <= p_alpha_threshold) {
		b++;
	}
	while (b > 0 && (float(b - 1) / 255.0f) > p_alpha_threshold) {
		b--;
	}
	return b;
}

static Ref<Image> prepare_alpha_scan_image(const Ref<Image> &p_img, int &r_stride, int &r_alpha_offset, bool &r_always_opaque) {
	r_stride = 0;
	r_alpha_offset = 0;
	r_always_opaque = false;
	if (p_img.is_null() || p_img->is_empty()) {
		return Ref<Image>();
	}
	const Image::Format fmt = p_img->get_format();
	if (fmt == Image::FORMAT_RGBA8) {
		r_stride = 4;
		r_alpha_offset = 3;
		return p_img;
	}
	if (fmt == Image::FORMAT_LA8) {
		r_stride = 2;
		r_alpha_offset = 1;
		return p_img;
	}
	if (fmt == Image::FORMAT_RGB8 || fmt == Image::FORMAT_L8 || fmt == Image::FORMAT_R8 || fmt == Image::FORMAT_RG8 || fmt == Image::FORMAT_RGB565) {
		r_always_opaque = true;
		return p_img;
	}
	Ref<Image> tmp = p_img->duplicate();
	if (tmp.is_null()) {
		return Ref<Image>();
	}
	if (tmp->is_compressed() && tmp->decompress() != OK) {
		return Ref<Image>();
	}
	tmp->convert(Image::FORMAT_RGBA8);
	r_stride = 4;
	r_alpha_offset = 3;
	return tmp;
}

static bool region_has_opaque_pixels(const Ref<Texture2D> &p_texture, const Ref<Image> &p_image, const Rect2i &p_region, float p_alpha_threshold) {
	if (p_image.is_valid() && !p_image->is_empty()) {
		const int min_opaque_byte = alpha_threshold_to_min_opaque_byte(p_alpha_threshold);
		if (min_opaque_byte > 255) {
			return false;
		}
		int stride = 0;
		int alpha_offset = 0;
		bool always_opaque = false;
		Ref<Image> scan_img = prepare_alpha_scan_image(p_image, stride, alpha_offset, always_opaque);
		if (scan_img.is_null()) {
			return false;
		}
		const int img_w = scan_img->get_width();
		const int img_h = scan_img->get_height();
		const int x0 = MAX(0, p_region.position.x);
		const int y0 = MAX(0, p_region.position.y);
		const int x1 = MIN(img_w, p_region.get_end().x);
		const int y1 = MIN(img_h, p_region.get_end().y);
		if (x0 >= x1 || y0 >= y1) {
			return false;
		}
		if (always_opaque) {
			return true;
		}
		const uint8_t *data = scan_img->ptr();
		if (!data || scan_img->get_data_size() < (int64_t)img_w * (int64_t)img_h * stride) {
			return false;
		}
		const size_t row_bytes = (size_t)img_w * (size_t)stride;
		for (int y = y0; y < y1; y++) {
			const uint8_t *p = data + (size_t)y * row_bytes + (size_t)x0 * (size_t)stride + alpha_offset;
			for (int x = x0; x < x1; x++) {
				if (*p >= min_opaque_byte) {
					return true;
				}
				p += stride;
			}
		}
		return false;
	}

	if (p_texture.is_valid()) {
		for (int x = p_region.position.x; x < p_region.get_end().x; x++) {
			for (int y = p_region.position.y; y < p_region.get_end().y; y++) {
				if (p_texture->is_pixel_opaque(x, y)) {
					return true;
				}
			}
		}
	}
	return false;
}

static Ref<TileSet> load_tileset(const AuthoringContext &p_ctx, const String &p_path, String &r_res_path, String &r_abs_path, AuthoringOpResult &r_err) {
	r_res_path = resolve_res_path(p_ctx, p_path);
	r_abs_path = resolve_abs_path(p_ctx, p_path);
	if (!FileAccess::exists(r_abs_path) && !ResourceLoader::exists(r_res_path)) {
		r_err = AuthoringOpResult::failure("RESOURCE_NOT_FOUND", p_path, vformat("TileSet file not found: %s", p_path));
		return Ref<TileSet>();
	}
	Ref<Resource> res = ResourceLoader::load(r_res_path, "TileSet", ResourceFormatLoader::CACHE_MODE_REPLACE);
	Ref<TileSet> ts = res;
	if (ts.is_null()) {
		r_err = AuthoringOpResult::failure("INVALID_RESOURCE_TYPE", p_path, vformat("Resource is not a valid TileSet: %s", p_path));
		return Ref<TileSet>();
	}
	return ts;
}

static Error save_tileset(AuthoringContext &p_ctx, const Ref<TileSet> &p_ts, const String &p_res_path, const String &p_abs_path, bool p_is_create = false) {
	if (p_ctx.dry_run) {
		return OK;
	}
	record_dir_chain(p_ctx, p_abs_path.get_base_dir());
	if (p_ctx.session) {
		if (p_is_create) {
			p_ctx.session->transaction().record_file_creation(p_abs_path);
		} else {
			p_ctx.session->transaction().record_file_mutation(p_abs_path);
		}
		p_ctx.session->transaction().record_resource_cache_touch(p_res_path);
	}
	Error err = ResourceSaver::save(p_ts, p_res_path);
	if (err == OK) {
		p_ts->set_path(p_res_path, true);
	}
	return err;
}

struct SceneHandle {
	String res_path;
	String abs_path;
	Node *root = nullptr;
	bool owned_by_session = false;

	void release() {
		if (root && !owned_by_session) {
			memdelete(root);
		}
		root = nullptr;
	}

	~SceneHandle() {
		release();
	}
};

static bool open_scene_for_edit(AuthoringContext &p_ctx, const String &p_scene_path, SceneHandle &r_handle, AuthoringOpResult &r_err) {
	r_handle.res_path = resolve_res_path(p_ctx, p_scene_path);
	r_handle.abs_path = resolve_abs_path(p_ctx, p_scene_path);

	if (p_ctx.session && p_ctx.session->has_open_scene(r_handle.res_path)) {
		r_handle.root = p_ctx.session->get_open_scene(r_handle.res_path);
		r_handle.owned_by_session = true;
		if (r_handle.root) {
			return true;
		}
	}

	if (!FileAccess::exists(r_handle.abs_path) && !ResourceLoader::exists(r_handle.res_path)) {
		r_err = AuthoringOpResult::failure("SCENE_NOT_FOUND", p_scene_path, vformat("Scene file not found: %s", p_scene_path));
		return false;
	}

	Ref<PackedScene> ps = ResourceLoader::load(r_handle.res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
	if (ps.is_null()) {
		r_err = AuthoringOpResult::failure("SCENE_LOAD_FAILED", p_scene_path, vformat("Failed to load PackedScene: %s", p_scene_path));
		return false;
	}

	r_handle.root = ps->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
	if (!r_handle.root) {
		r_err = AuthoringOpResult::failure("SCENE_INSTANTIATE_FAILED", p_scene_path, vformat("Failed to instantiate PackedScene: %s", p_scene_path));
		return false;
	}
	r_handle.owned_by_session = false;
	return true;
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

static Error save_scene_handle(AuthoringContext &p_ctx, SceneHandle &p_handle) {
	if (p_ctx.dry_run) {
		return OK;
	}
	record_dir_chain(p_ctx, p_handle.abs_path.get_base_dir());
	if (p_ctx.session) {
		p_ctx.session->transaction().record_file_mutation(p_handle.abs_path);
		p_ctx.session->transaction().record_resource_cache_touch(p_handle.res_path);
	}
	Ref<PackedScene> packed;
	packed.instantiate();
	Error err = packed->pack(p_handle.root);
	if (err != OK) {
		return err;
	}
	err = ResourceSaver::save(packed, p_handle.res_path);
	if (err == OK && p_ctx.session && p_handle.owned_by_session) {
		p_ctx.session->mark_scene_dirty(p_handle.res_path, false);
	}
	return err;
}

static AuthoringOpResult cmd_tileset_create(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String path = p_args.get("path", p_args.get("tileset_path", ""));
	if (path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.create", "Missing required argument 'path'.");
	}

	Ref<TileSet> ts;
	ts.instantiate();

	if (p_args.has("tile_size")) {
		Vector2i tile_size;
		if (!parse_vec2i(p_args["tile_size"], tile_size) || tile_size.x <= 0 || tile_size.y <= 0) {
			return AuthoringOpResult::failure("INVALID_ARGS", "tile_size", "'tile_size' must be a positive [width, height] integer pair.");
		}
		ts->set_tile_size(tile_size);
	}

	if (p_args.has("tile_shape")) {
		TileSet::TileShape shape = TileSet::TILE_SHAPE_SQUARE;
		if (!parse_tile_shape(String(p_args["tile_shape"]), shape)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "tile_shape", "Invalid 'tile_shape'. Expected one of: square, isometric, half_offset_square, hexagon.");
		}
		ts->set_tile_shape(shape);
	}

	if (p_args.has("tile_layout")) {
		TileSet::TileLayout layout = TileSet::TILE_LAYOUT_STACKED;
		if (!parse_tile_layout(String(p_args["tile_layout"]), layout)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "tile_layout", "Invalid 'tile_layout'.");
		}
		ts->set_tile_layout(layout);
	}

	if (p_args.has("tile_offset_axis")) {
		String axis = String(p_args["tile_offset_axis"]).to_lower();
		if (axis == "horizontal") {
			ts->set_tile_offset_axis(TileSet::TILE_OFFSET_AXIS_HORIZONTAL);
		} else if (axis == "vertical") {
			ts->set_tile_offset_axis(TileSet::TILE_OFFSET_AXIS_VERTICAL);
		} else {
			return AuthoringOpResult::failure("INVALID_ARGS", "tile_offset_axis", "Expected 'horizontal' or 'vertical'.");
		}
	}

#ifndef PHYSICS_2D_DISABLED
	if (p_args.has("physics_layers")) {
		Variant pl = p_args["physics_layers"];
		if (pl.get_type() == Variant::INT) {
			int count = (int)pl;
			for (int i = 0; i < count; i++) {
				ts->add_physics_layer();
			}
		} else if (pl.get_type() == Variant::ARRAY) {
			Array arr = pl;
			for (int i = 0; i < arr.size(); i++) {
				ts->add_physics_layer();
				if (arr[i].get_type() == Variant::DICTIONARY) {
					Dictionary d = arr[i];
					if (d.has("collision_layer")) {
						ts->set_physics_layer_collision_layer(i, (uint32_t)(int64_t)d["collision_layer"]);
					}
					if (d.has("collision_mask")) {
						ts->set_physics_layer_collision_mask(i, (uint32_t)(int64_t)d["collision_mask"]);
					}
					if (d.has("collision_priority")) {
						ts->set_physics_layer_collision_priority(i, (real_t)(double)d["collision_priority"]);
					}
				}
			}
		}
	}
#endif // PHYSICS_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
	if (p_args.has("navigation_layers")) {
		Variant nl = p_args["navigation_layers"];
		if (nl.get_type() == Variant::INT) {
			int count = (int)nl;
			for (int i = 0; i < count; i++) {
				ts->add_navigation_layer();
			}
		} else if (nl.get_type() == Variant::ARRAY) {
			Array arr = nl;
			for (int i = 0; i < arr.size(); i++) {
				ts->add_navigation_layer();
				if (arr[i].get_type() == Variant::DICTIONARY) {
					Dictionary d = arr[i];
					if (d.has("layers")) {
						ts->set_navigation_layer_layers(i, (uint32_t)(int64_t)d["layers"]);
					}
				}
			}
		}
	}
#endif // NAVIGATION_2D_DISABLED

	if (p_args.has("occlusion_layers")) {
		Variant ol = p_args["occlusion_layers"];
		if (ol.get_type() == Variant::INT) {
			int count = (int)ol;
			for (int i = 0; i < count; i++) {
				ts->add_occlusion_layer();
			}
		} else if (ol.get_type() == Variant::ARRAY) {
			Array arr = ol;
			for (int i = 0; i < arr.size(); i++) {
				ts->add_occlusion_layer();
				if (arr[i].get_type() == Variant::DICTIONARY) {
					Dictionary d = arr[i];
					if (d.has("light_mask")) {
						ts->set_occlusion_layer_light_mask(i, (int)d["light_mask"]);
					}
					if (d.has("sdf_collision")) {
						ts->set_occlusion_layer_sdf_collision(i, (bool)d["sdf_collision"]);
					}
				}
			}
		}
	}

	if (p_args.has("terrain_sets") && p_args["terrain_sets"].get_type() == Variant::ARRAY) {
		Array sets = p_args["terrain_sets"];
		for (int i = 0; i < sets.size(); i++) {
			ts->add_terrain_set();
			if (sets[i].get_type() == Variant::DICTIONARY) {
				Dictionary sd = sets[i];
				if (sd.has("mode")) {
					TileSet::TerrainMode mode = TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES;
					if (!parse_terrain_mode(String(sd["mode"]), mode)) {
						return AuthoringOpResult::failure("INVALID_ARGS", "terrain_sets", vformat("Invalid terrain mode: %s", String(sd["mode"])));
					}
					ts->set_terrain_set_mode(i, mode);
				}
				if (sd.has("terrains") && sd["terrains"].get_type() == Variant::ARRAY) {
					Array terrains = sd["terrains"];
					for (int t = 0; t < terrains.size(); t++) {
						ts->add_terrain(i);
						if (terrains[t].get_type() == Variant::DICTIONARY) {
							Dictionary td = terrains[t];
							if (td.has("name")) {
								ts->set_terrain_name(i, t, String(td["name"]));
							}
							if (td.has("color")) {
								ts->set_terrain_color(i, t, parse_color(td["color"]));
							}
						} else if (terrains[t].get_type() == Variant::STRING) {
							ts->set_terrain_name(i, t, String(terrains[t]));
						}
					}
				}
			}
		}
	}

	if (p_args.has("custom_data_layers") && p_args["custom_data_layers"].get_type() == Variant::ARRAY) {
		Array custom_layers = p_args["custom_data_layers"];
		for (int i = 0; i < custom_layers.size(); i++) {
			if (custom_layers[i].get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary cd = custom_layers[i];
			ts->add_custom_data_layer();
			if (cd.has("name")) {
				ts->set_custom_data_layer_name(i, String(cd["name"]));
			}
			if (cd.has("type")) {
				Variant tv = cd["type"];
				if (tv.get_type() == Variant::INT) {
					ts->set_custom_data_layer_type(i, (Variant::Type)(int)tv);
				} else if (tv.get_type() == Variant::STRING) {
					Variant::Type vt = Variant::NIL;
					if (parse_variant_type_name(String(tv), vt)) {
						ts->set_custom_data_layer_type(i, vt);
					}
				}
			}
		}
	}

	String res_path = resolve_res_path(p_ctx, path);
	String abs_path = resolve_abs_path(p_ctx, path);
	Error err = save_tileset(p_ctx, ts, res_path, abs_path, true);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["path"] = res_path;
	out["tile_size"] = vec2i_to_array(ts->get_tile_size());
	out["tile_shape"] = tile_shape_to_string(ts->get_tile_shape());
#ifndef PHYSICS_2D_DISABLED
	out["physics_layers_count"] = ts->get_physics_layers_count();
#endif
#ifndef NAVIGATION_2D_DISABLED
	out["navigation_layers_count"] = ts->get_navigation_layers_count();
#endif
	out["occlusion_layers_count"] = ts->get_occlusion_layers_count();
	out["terrain_sets_count"] = ts->get_terrain_sets_count();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tileset_auto_slice_atlas(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	String texture_path = p_args.get("texture_path", "");
	if (tileset_path.is_empty() || texture_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.auto_slice_atlas", "Requires 'tileset_path' and 'texture_path'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	Ref<Image> img;
	String tex_err;
	Ref<Texture2D> texture = load_texture_flexible(p_ctx, texture_path, img, tex_err);
	if (texture.is_null()) {
		return AuthoringOpResult::failure("TEXTURE_LOAD_FAILED", texture_path, tex_err);
	}

	int requested_source_id = p_args.has("source_id") ? (int)p_args["source_id"] : -1;
	Ref<TileSetAtlasSource> atlas_source;
	int source_id = -1;

	if (requested_source_id >= 0 && ts->has_source(requested_source_id)) {
		atlas_source = ts->get_source(requested_source_id);
		if (atlas_source.is_null()) {
			return AuthoringOpResult::failure("INVALID_SOURCE_TYPE", vformat("%d", requested_source_id), "Existing source_id is not a TileSetAtlasSource.");
		}
		source_id = requested_source_id;
	} else {
		atlas_source.instantiate();
		source_id = ts->add_source(atlas_source, requested_source_id);
	}

	if (p_args.has("source_name")) {
		atlas_source->set_name(String(p_args["source_name"]));
	}

	Vector2i region_size = ts->get_tile_size();
	if (p_args.has("texture_region_size")) {
		if (!parse_vec2i(p_args["texture_region_size"], region_size) || region_size.x <= 0 || region_size.y <= 0) {
			return AuthoringOpResult::failure("INVALID_ARGS", "texture_region_size", "'texture_region_size' must be a positive [w, h] integer pair.");
		}
	}

	Vector2i margins(0, 0);
	if (p_args.has("margins") && !parse_vec2i(p_args["margins"], margins)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "margins", "'margins' must be [x, y].");
	}

	Vector2i separation(0, 0);
	if (p_args.has("separation") && !parse_vec2i(p_args["separation"], separation)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "separation", "'separation' must be [x, y].");
	}

	float alpha_threshold = p_args.has("alpha_threshold") ? (float)(double)p_args["alpha_threshold"] : 0.0f;
	alpha_threshold = CLAMP(alpha_threshold, 0.0f, 1.0f);

	bool replace_existing = p_args.get("replace_existing_tiles", false);
	if (replace_existing) {
		Vector<Vector2i> existing;
		for (int i = 0; i < atlas_source->get_tiles_count(); i++) {
			existing.push_back(atlas_source->get_tile_id(i));
		}
		for (const Vector2i &coords : existing) {
			atlas_source->remove_tile(coords);
		}
	}

	if (p_args.has("use_texture_padding")) {
		atlas_source->set_use_texture_padding((bool)p_args["use_texture_padding"]);
	}

	atlas_source->set_texture(texture);
	atlas_source->set_margins(margins);
	atlas_source->set_separation(separation);
	atlas_source->set_texture_region_size(region_size);

	// Exact cell-by-cell pixel alpha scanning algorithm from TileSetAtlasSourceEditor::_auto_create_tiles.
	Ref<Image> scan_img = img;
	if (img.is_valid() && !img->is_empty()) {
		int dummy_stride = 0;
		int dummy_alpha_offset = 0;
		bool dummy_always_opaque = false;
		scan_img = prepare_alpha_scan_image(img, dummy_stride, dummy_alpha_offset, dummy_always_opaque);
	}
	Size2i grid_size = atlas_source->get_atlas_grid_size();
	Array created_coords;
	for (int y = 0; y < grid_size.y; y++) {
		for (int x = 0; x < grid_size.x; x++) {
			Vector2i coords(x, y);
			if (atlas_source->get_tile_at_coords(coords) == TileSetSource::INVALID_ATLAS_COORDS) {
				Rect2i region(margins + (coords * (region_size + separation)), region_size);
				if (region_has_opaque_pixels(texture, scan_img, region, alpha_threshold)) {
					atlas_source->create_tile(coords);
					created_coords.push_back(vec2i_to_array(coords));
				}
			}
		}
	}

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Array all_coords;
	for (int i = 0; i < atlas_source->get_tiles_count(); i++) {
		all_coords.push_back(vec2i_to_array(atlas_source->get_tile_id(i)));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["texture_path"] = resolve_res_path(p_ctx, texture_path);
	out["source_id"] = source_id;
	out["grid_size"] = vec2i_to_array(grid_size);
	out["texture_region_size"] = vec2i_to_array(region_size);
	out["created_count"] = created_coords.size();
	out["total_tiles_count"] = atlas_source->get_tiles_count();
	out["atlas_coords"] = created_coords;
	out["all_atlas_coords"] = all_coords;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tileset_prune_empty_tiles(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	if (tileset_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.prune_empty_tiles", "Missing required argument 'tileset_path'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	float alpha_threshold = p_args.has("alpha_threshold") ? CLAMP((float)(double)p_args["alpha_threshold"], 0.0f, 1.0f) : 0.0f;
	bool remove_outside = p_args.get("remove_outside_texture", true);

	Vector<int> source_ids;
	if (p_args.has("source_id")) {
		int sid = (int)p_args["source_id"];
		if (!ts->has_source(sid)) {
			return AuthoringOpResult::failure("SOURCE_NOT_FOUND", vformat("%d", sid), vformat("TileSet has no source_id %d.", sid));
		}
		source_ids.push_back(sid);
	} else {
		for (int i = 0; i < ts->get_source_count(); i++) {
			source_ids.push_back(ts->get_source_id(i));
		}
	}

	Array removed_tiles;
	for (int sid : source_ids) {
		Ref<TileSetAtlasSource> atlas_source = ts->get_source(sid);
		if (atlas_source.is_null()) {
			continue;
		}
		Ref<Texture2D> texture = atlas_source->get_texture();
		if (texture.is_null()) {
			continue;
		}
		Ref<Image> img = texture->get_image();
		if (img.is_valid() && !img->is_empty()) {
			int dummy_stride = 0;
			int dummy_alpha_offset = 0;
			bool dummy_always_opaque = false;
			img = prepare_alpha_scan_image(img, dummy_stride, dummy_alpha_offset, dummy_always_opaque);
		}

		Vector2i margins = atlas_source->get_margins();
		Vector2i separation = atlas_source->get_separation();
		Vector2i region_size = atlas_source->get_texture_region_size();
		Vector2i grid_size = atlas_source->get_atlas_grid_size();

		Vector<Vector2i> to_remove;
		for (int i = 0; i < atlas_source->get_tiles_count(); i++) {
			Vector2i coords = atlas_source->get_tile_id(i);
			Vector2i size_in_atlas = atlas_source->get_tile_size_in_atlas(coords);

			if ((coords.x + size_in_atlas.x) > grid_size.x || (coords.y + size_in_atlas.y) > grid_size.y) {
				if (remove_outside) {
					to_remove.push_back(coords);
				}
				continue;
			}

			Rect2i region(margins + (coords * (region_size + separation)), region_size * size_in_atlas);
			if (!region_has_opaque_pixels(texture, img, region, alpha_threshold)) {
				to_remove.push_back(coords);
			}
		}

		for (const Vector2i &coords : to_remove) {
			atlas_source->remove_tile(coords);
			Dictionary item;
			item["source_id"] = sid;
			item["atlas_coords"] = vec2i_to_array(coords);
			removed_tiles.push_back(item);
		}
	}

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["removed_count"] = removed_tiles.size();
	out["removed_tiles"] = removed_tiles;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tileset_merge_atlases(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	String output_texture_path = p_args.get("output_texture_path", "");
	if (tileset_path.is_empty() || output_texture_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.merge_atlases", "Requires 'tileset_path' and 'output_texture_path'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	Vector<int> source_ids;
	Vector<Ref<TileSetAtlasSource>> atlas_sources;
	if (p_args.has("source_ids") && p_args["source_ids"].get_type() == Variant::ARRAY) {
		Array ids = p_args["source_ids"];
		for (int i = 0; i < ids.size(); i++) {
			int sid = (int)ids[i];
			if (!ts->has_source(sid)) {
				return AuthoringOpResult::failure("SOURCE_NOT_FOUND", vformat("%d", sid), vformat("TileSet has no source_id %d.", sid));
			}
			Ref<TileSetAtlasSource> src = ts->get_source(sid);
			if (src.is_null() || src->get_texture().is_null()) {
				return AuthoringOpResult::failure("INVALID_SOURCE", vformat("%d", sid), vformat("Source %d is not a TileSetAtlasSource with a valid texture.", sid));
			}
			source_ids.push_back(sid);
			atlas_sources.push_back(src);
		}
	} else {
		for (int i = 0; i < ts->get_source_count(); i++) {
			int sid = ts->get_source_id(i);
			Ref<TileSetAtlasSource> src = ts->get_source(sid);
			if (src.is_valid() && src->get_texture().is_valid()) {
				source_ids.push_back(sid);
				atlas_sources.push_back(src);
			}
		}
	}

	if (atlas_sources.size() < 2) {
		return AuthoringOpResult::failure("INVALID_ARGS", "source_ids", "At least 2 TileSetAtlasSource entries with valid textures are required to merge.");
	}

	int max_columns = MAX(1, (int)p_args.get("max_columns", 20));
	bool delete_originals = p_args.get("delete_originals", false);

	// 2-Pass atlas merge algorithm (exact layout from AtlasMergingDialog::_generate_merged,
	// with single final Image::create_empty allocation eliminating O(T^2) crop() reallocations).
	Vector2i new_texture_region_size;
	for (int source_index = 0; source_index < atlas_sources.size(); source_index++) {
		new_texture_region_size = new_texture_region_size.max(atlas_sources[source_index]->get_texture_region_size());
	}

	struct AtlasBlitOp {
		int source_index = 0;
		Rect2i src_rect;
		Vector2i dst_pos;
	};

	Vector<Ref<Image>> input_images;
	input_images.resize(atlas_sources.size());
	Vector<HashMap<Vector2i, Vector2i>> merged_mapping;
	merged_mapping.resize(atlas_sources.size());
	LocalVector<AtlasBlitOp> blit_ops;

	Vector2i atlas_offset;
	int line_height = 0;
	int max_w = 1;
	int max_h = 1;

	// Pass 1: Prepare input images, compute tile placements & blit plan, and track final (max_w, max_h).
	for (int source_index = 0; source_index < atlas_sources.size(); source_index++) {
		const Ref<TileSetAtlasSource> &atlas_source = atlas_sources[source_index];
		Ref<Image> input_image = atlas_source->get_texture()->get_image();
		if (input_image.is_null() || input_image->is_empty()) {
			return AuthoringOpResult::failure("TEXTURE_IMAGE_EMPTY", vformat("%d", source_ids[source_index]), "Atlas source texture has no readable image data.");
		}
		if (input_image->is_compressed()) {
			input_image = input_image->duplicate();
			input_image->decompress();
		}
		if (input_image->get_format() != Image::FORMAT_RGBA8) {
			input_image = input_image->duplicate();
			input_image->convert(Image::FORMAT_RGBA8);
		}
		input_images.write[source_index] = input_image;

		Vector2i atlas_size;
		const int tiles_count = atlas_source->get_tiles_count();
		for (int tile_index = 0; tile_index < tiles_count; tile_index++) {
			Vector2i tile_id = atlas_source->get_tile_id(tile_index);
			Vector2i size_in_atlas = atlas_source->get_tile_size_in_atlas(tile_id);
			atlas_size = atlas_size.max(tile_id + size_in_atlas);

			Rect2i new_tile_rect_in_atlas(atlas_offset + tile_id, size_in_atlas);
			int columns = atlas_source->get_tile_animation_columns(tile_id);
			Vector2i anim_separation = atlas_source->get_tile_animation_separation(tile_id);

			const int frame_count = atlas_source->get_tile_animation_frames_count(tile_id);
			for (int frame = 0; frame < frame_count; frame++) {
				Rect2i src_rect = atlas_source->get_tile_texture_region(tile_id, frame);
				Vector2i new_position = new_tile_rect_in_atlas.position * new_texture_region_size;

				if (frame > 0) {
					Vector2i frame_coords;
					if (columns > 0) {
						frame_coords = new_tile_rect_in_atlas.position + (size_in_atlas + anim_separation) * Vector2i(frame % columns, frame / columns);
					} else {
						frame_coords = new_tile_rect_in_atlas.position + (size_in_atlas + anim_separation) * Vector2i(frame, 0);
					}
					atlas_size.x = MAX(frame_coords.x + 1, atlas_size.x);
					atlas_size.y = MAX(frame_coords.y + 1, atlas_size.y);
					new_position = frame_coords * new_texture_region_size;
				}

				Rect2i dst_rect_wide(new_position, new_tile_rect_in_atlas.size * new_texture_region_size);
				max_w = MAX(max_w, dst_rect_wide.get_end().x);
				max_h = MAX(max_h, dst_rect_wide.get_end().y);
				blit_ops.push_back({ source_index, src_rect, dst_rect_wide.get_center() - src_rect.size / 2 });
			}

			merged_mapping.write[source_index][tile_id] = new_tile_rect_in_atlas.position;
		}

		line_height = MAX(atlas_size.y, line_height);
		atlas_offset.x += atlas_size.x;
		if (atlas_offset.x >= max_columns) {
			atlas_offset.x = 0;
			atlas_offset.y += line_height;
			line_height = 0;
		}
	}

	// Pass 2: Allocate final output image once and blit all frames.
	Ref<Image> output_image = Image::create_empty(max_w, max_h, false, Image::FORMAT_RGBA8);
	for (uint32_t bi = 0; bi < blit_ops.size(); bi++) {
		const AtlasBlitOp &op = blit_ops[bi];
		output_image->blit_rect(input_images[op.source_index], op.src_rect, op.dst_pos);
	}

	String out_tex_res = resolve_res_path(p_ctx, output_texture_path);
	String out_tex_abs = resolve_abs_path(p_ctx, output_texture_path);
	if (!p_ctx.dry_run) {
		record_dir_chain(p_ctx, out_tex_abs.get_base_dir());
		if (p_ctx.session) {
			p_ctx.session->transaction().record_file_creation(out_tex_abs);
			p_ctx.session->transaction().record_resource_cache_touch(out_tex_res);
		}
		Error png_err = output_image->save_png(out_tex_abs);
		if (png_err != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", out_tex_res, vformat("Failed to write merged atlas PNG (err=%d).", (int)png_err));
		}
	}

	Ref<Texture2D> merged_texture;
	if (!p_ctx.dry_run && ResourceLoader::exists(out_tex_res)) {
		merged_texture = ResourceLoader::load(out_tex_res, "Texture2D", ResourceFormatLoader::CACHE_MODE_REPLACE);
	}
	if (merged_texture.is_null()) {
		merged_texture = ImageTexture::create_from_image(output_image);
	}

	Ref<TileSetAtlasSource> merged;
	merged.instantiate();
	String merged_name = p_args.has("merged_source_name") ? String(p_args["merged_source_name"]) : atlas_sources[0]->get_name();
	merged->set_name(merged_name);
	merged->set_texture(merged_texture);
	merged->set_texture_region_size(new_texture_region_size);

	int next_id = ts->get_next_source_id();
	ts->add_source(merged, next_id);

	// Hoist static TileData storage property list & ClassDB default values once outside the per-tile copy loop.
	struct CachedTileDataProp {
		StringName name;
		Variant default_value;
		bool is_script = false;
	};
	LocalVector<CachedTileDataProp> cached_tile_props;
	{
		List<PropertyInfo> static_props;
		ClassDB::get_property_list("TileData", &static_props);
		for (const PropertyInfo &property : static_props) {
			if (!(property.usage & PROPERTY_USAGE_STORAGE)) {
				continue;
			}
			CachedTileDataProp entry;
			entry.name = property.name;
			entry.default_value = ClassDB::class_get_default_property_value("TileData", property.name);
			entry.is_script = (property.name == "script");
			cached_tile_props.push_back(entry);
		}
	}
	const int occlusion_layers_count = ts->get_occlusion_layers_count();
#ifndef PHYSICS_2D_DISABLED
	const int physics_layers_count = ts->get_physics_layers_count();
#endif
#ifndef NAVIGATION_2D_DISABLED
	const int navigation_layers_count = ts->get_navigation_layers_count();
#endif
	const int custom_data_layers_count = ts->get_custom_data_layers_count();

	int merged_tiles_count = 0;
	Array mapping_out;
	for (int source_index = 0; source_index < atlas_sources.size(); source_index++) {
		const Ref<TileSetAtlasSource> &atlas_source = atlas_sources[source_index];
		for (const KeyValue<Vector2i, Vector2i> &tile_mapping : merged_mapping[source_index]) {
			for (int alt_idx = 0; alt_idx < atlas_source->get_alternative_tiles_count(tile_mapping.key); alt_idx++) {
				int alt_id = atlas_source->get_alternative_tile_id(tile_mapping.key, alt_idx);
				int dst_alt_id = alt_id;
				if (alt_id == 0) {
					merged->create_tile(tile_mapping.value, atlas_source->get_tile_size_in_atlas(tile_mapping.key));
					merged->set_tile_animation_columns(tile_mapping.value, atlas_source->get_tile_animation_columns(tile_mapping.key));
					merged->set_tile_animation_separation(tile_mapping.value, atlas_source->get_tile_animation_separation(tile_mapping.key));
					merged->set_tile_animation_speed(tile_mapping.value, atlas_source->get_tile_animation_speed(tile_mapping.key));
					merged->set_tile_animation_mode(tile_mapping.value, atlas_source->get_tile_animation_mode(tile_mapping.key));

					int frames = atlas_source->get_tile_animation_frames_count(tile_mapping.key);
					merged->set_tile_animation_frames_count(tile_mapping.value, frames);
					for (int f = 0; f < frames; f++) {
						merged->set_tile_animation_frame_duration(tile_mapping.value, f, atlas_source->get_tile_animation_frame_duration(tile_mapping.key, f));
					}
					merged->set_tile_animation_speed(tile_mapping.value, atlas_source->get_tile_animation_speed(tile_mapping.key));
					merged_tiles_count++;
				} else {
					dst_alt_id = merged->create_alternative_tile(tile_mapping.value, alt_id);
				}

				TileData *src_tile_data = atlas_source->get_tile_data(tile_mapping.key, alt_id);
				TileData *dst_tile_data = merged->get_tile_data(tile_mapping.value, dst_alt_id);
				if (src_tile_data && dst_tile_data) {
					if (src_tile_data->get_script_instance() != nullptr) {
						List<PropertyInfo> properties;
						src_tile_data->get_property_list(&properties);
						for (const PropertyInfo &property : properties) {
							if (!(property.usage & PROPERTY_USAGE_STORAGE)) {
								continue;
							}
							Variant value = src_tile_data->get(property.name);
							Variant default_value = ClassDB::class_get_default_property_value("TileData", property.name);
							if (default_value.get_type() != Variant::NIL && bool(Variant::evaluate(Variant::OP_EQUAL, value, default_value))) {
								continue;
							}
							if (property.name == "script" && value.is_null()) {
								continue;
							}
							dst_tile_data->set(property.name, value);
						}
					} else {
						// Copy hoisted static ClassDB TileData properties.
						for (uint32_t pi = 0; pi < cached_tile_props.size(); pi++) {
							const CachedTileDataProp &prop = cached_tile_props[pi];
							Variant value = src_tile_data->get(prop.name);
							if (prop.default_value.get_type() != Variant::NIL && bool(Variant::evaluate(Variant::OP_EQUAL, value, prop.default_value))) {
								continue;
							}
							if (prop.is_script && value.is_null()) {
								continue;
							}
							dst_tile_data->set(prop.name, value);
						}

						// Copy dynamic TileSet-layered TileData properties directly without per-tile get_property_list().
						for (int l = 0; l < occlusion_layers_count; l++) {
							const int occ_count = src_tile_data->get_occluder_polygons_count(l);
							if (occ_count > 0) {
								dst_tile_data->set_occluder_polygons_count(l, occ_count);
								for (int p = 0; p < occ_count; p++) {
									Ref<OccluderPolygon2D> occ = src_tile_data->get_occluder_polygon(l, p);
									if (occ.is_valid()) {
										dst_tile_data->set_occluder_polygon(l, p, occ);
									}
								}
							}
						}

#ifndef PHYSICS_2D_DISABLED
						for (int l = 0; l < physics_layers_count; l++) {
							const Vector2 lv = src_tile_data->get_constant_linear_velocity(l);
							if (lv != Vector2()) {
								dst_tile_data->set_constant_linear_velocity(l, lv);
							}
							const real_t av = src_tile_data->get_constant_angular_velocity(l);
							if (av != 0.0) {
								dst_tile_data->set_constant_angular_velocity(l, av);
							}
							const int poly_count = src_tile_data->get_collision_polygons_count(l);
							if (poly_count > 0) {
								dst_tile_data->set_collision_polygons_count(l, poly_count);
								for (int p = 0; p < poly_count; p++) {
									dst_tile_data->set_collision_polygon_points(l, p, src_tile_data->get_collision_polygon_points(l, p));
									dst_tile_data->set_collision_polygon_one_way(l, p, src_tile_data->is_collision_polygon_one_way(l, p));
									dst_tile_data->set_collision_polygon_one_way_margin(l, p, src_tile_data->get_collision_polygon_one_way_margin(l, p));
								}
							}
						}
#endif // PHYSICS_2D_DISABLED

						if (src_tile_data->get_terrain_set() >= 0) {
							for (int b = 0; b < TileSet::CELL_NEIGHBOR_MAX; b++) {
								const TileSet::CellNeighbor bit = TileSet::CellNeighbor(b);
								if (src_tile_data->is_valid_terrain_peering_bit(bit)) {
									const int pv = src_tile_data->get_terrain_peering_bit(bit);
									if (pv != -1) {
										dst_tile_data->set_terrain_peering_bit(bit, pv);
									}
								}
							}
						}

#ifndef NAVIGATION_2D_DISABLED
						for (int l = 0; l < navigation_layers_count; l++) {
							Ref<NavigationPolygon> np = src_tile_data->get_navigation_polygon(l);
							if (np.is_valid()) {
								dst_tile_data->set_navigation_polygon(l, np);
							}
						}
#endif // NAVIGATION_2D_DISABLED

						for (int l = 0; l < custom_data_layers_count; l++) {
							Variant cv = src_tile_data->get_custom_data_by_layer_id(l);
							if (cv != Variant()) {
								dst_tile_data->set_custom_data_by_layer_id(l, cv);
							}
						}
					}
				}
			}

			Dictionary entry;
			entry["from_source_id"] = source_ids[source_index];
			entry["from_coords"] = vec2i_to_array(tile_mapping.key);
			entry["to_source_id"] = next_id;
			entry["to_coords"] = vec2i_to_array(tile_mapping.value);
			mapping_out.push_back(entry);
		}
	}

	if (delete_originals) {
		for (int source_index = 0; source_index < atlas_sources.size(); source_index++) {
			int sid = source_ids[source_index];
			const Ref<TileSetAtlasSource> &tas = atlas_sources[source_index];
			for (int tile_index = 0; tile_index < tas->get_tiles_count(); tile_index++) {
				Vector2i tile_id = tas->get_tile_id(tile_index);
				if (merged_mapping[source_index].has(tile_id)) {
					ts->set_coords_level_tile_proxy(sid, tile_id, next_id, merged_mapping[source_index][tile_id]);
				}
			}
			ts->remove_source(sid);
		}
	}

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["merged_source_id"] = next_id;
	out["output_texture_path"] = out_tex_res;
	out["output_image_size"] = vec2i_to_array(Vector2i(output_image->get_width(), output_image->get_height()));
	out["texture_region_size"] = vec2i_to_array(new_texture_region_size);
	out["merged_tiles_count"] = merged_tiles_count;
	out["deleted_originals"] = delete_originals;
	out["mapping"] = mapping_out;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tileset_configure_terrains(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	if (tileset_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.configure_terrains", "Missing required argument 'tileset_path'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	if (p_args.has("terrain_sets") && p_args["terrain_sets"].get_type() == Variant::ARRAY) {
		Array sets = p_args["terrain_sets"];
		for (int i = 0; i < sets.size(); i++) {
			if (sets[i].get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary sd = sets[i];
			int set_idx = sd.has("index") ? (int)sd["index"] : i;
			while (ts->get_terrain_sets_count() <= set_idx) {
				ts->add_terrain_set();
			}
			if (sd.has("mode")) {
				TileSet::TerrainMode mode = TileSet::TERRAIN_MODE_MATCH_CORNERS_AND_SIDES;
				if (!parse_terrain_mode(String(sd["mode"]), mode)) {
					return AuthoringOpResult::failure("INVALID_ARGS", "terrain_sets", vformat("Invalid terrain mode '%s'.", String(sd["mode"])));
				}
				ts->set_terrain_set_mode(set_idx, mode);
			}
			if (sd.has("terrains") && sd["terrains"].get_type() == Variant::ARRAY) {
				Array terrains = sd["terrains"];
				for (int t = 0; t < terrains.size(); t++) {
					if (terrains[t].get_type() == Variant::STRING) {
						while (ts->get_terrains_count(set_idx) <= t) {
							ts->add_terrain(set_idx);
						}
						ts->set_terrain_name(set_idx, t, String(terrains[t]));
					} else if (terrains[t].get_type() == Variant::DICTIONARY) {
						Dictionary td = terrains[t];
						int t_idx = td.has("index") ? (int)td["index"] : t;
						while (ts->get_terrains_count(set_idx) <= t_idx) {
							ts->add_terrain(set_idx);
						}
						if (td.has("name")) {
							ts->set_terrain_name(set_idx, t_idx, String(td["name"]));
						}
						if (td.has("color")) {
							ts->set_terrain_color(set_idx, t_idx, parse_color(td["color"]));
						}
					}
				}
			}
		}
	}

	int updated_tiles = 0;
	Variant assignments_var = p_args.has("tile_assignments") ? p_args["tile_assignments"] : p_args.get("tiles", Variant());
	if (assignments_var.get_type() == Variant::ARRAY) {
		Array assignments = assignments_var;
		for (int i = 0; i < assignments.size(); i++) {
			if (assignments[i].get_type() != Variant::DICTIONARY) {
				continue;
			}
			Dictionary ad = assignments[i];
			int sid = (int)ad.get("source_id", 0);
			if (!ts->has_source(sid)) {
				return AuthoringOpResult::failure("SOURCE_NOT_FOUND", vformat("tile_assignments[%d]", i), vformat("Unknown source_id %d.", sid));
			}
			Ref<TileSetAtlasSource> atlas = ts->get_source(sid);
			if (atlas.is_null()) {
				return AuthoringOpResult::failure("INVALID_SOURCE_TYPE", vformat("tile_assignments[%d]", i), vformat("Source %d is not a TileSetAtlasSource.", sid));
			}

			Vector2i coords;
			if (!parse_vec2i(ad.get("atlas_coords", Variant()), coords)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("tile_assignments[%d].atlas_coords", i), "Missing or invalid 'atlas_coords' [x, y].");
			}
			int alt = (int)ad.get("alternative_tile", 0);
			if (!atlas->has_tile(coords)) {
				atlas->create_tile(coords);
			}
			TileData *td = atlas->get_tile_data(coords, alt);
			if (!td) {
				return AuthoringOpResult::failure("TILE_NOT_FOUND", vformat("tile_assignments[%d]", i), vformat("Tile (%d,%d) alt %d not found.", coords.x, coords.y, alt));
			}

			int terrain_set = (int)ad.get("terrain_set", 0);
			if (terrain_set >= 0 && terrain_set >= ts->get_terrain_sets_count()) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("tile_assignments[%d].terrain_set", i), vformat("terrain_set %d out of range (count=%d).", terrain_set, ts->get_terrain_sets_count()));
			}
			td->set_terrain_set(terrain_set);

			if (ad.has("terrain")) {
				td->set_terrain((int)ad["terrain"]);
			}

			if (ad.has("peering_bits") && ad["peering_bits"].get_type() == Variant::DICTIONARY) {
				Dictionary pb = ad["peering_bits"];
				Array keys = pb.keys();
				for (int k = 0; k < keys.size(); k++) {
					String bit_name = String(keys[k]);
					TileSet::CellNeighbor bit;
					if (!parse_peering_bit(bit_name, bit)) {
						return AuthoringOpResult::failure("INVALID_ARGS", vformat("tile_assignments[%d].peering_bits.%s", i, bit_name), vformat("Unknown peering bit name '%s'.", bit_name));
					}
					if (terrain_set >= 0 && !ts->is_valid_terrain_peering_bit(terrain_set, bit)) {
						return AuthoringOpResult::failure("INVALID_PEERING_BIT", vformat("tile_assignments[%d].peering_bits.%s", i, bit_name), vformat("Peering bit '%s' is not valid for terrain_set %d's mode/shape.", bit_name, terrain_set));
					}
					td->set_terrain_peering_bit(bit, (int)pb[keys[k]]);
				}
			}
			updated_tiles++;
		}
	}

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["terrain_sets_count"] = ts->get_terrain_sets_count();
	out["updated_tiles_count"] = updated_tiles;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tileset_set_tile_physics(const Dictionary &p_args, AuthoringContext &p_ctx) {
#ifdef PHYSICS_2D_DISABLED
	return AuthoringOpResult::failure("UNSUPPORTED", "tileset.set_tile_physics", "2D physics is disabled in this build.");
#else
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	if (tileset_path.is_empty() || !p_args.has("atlas_coords") || !p_args.has("polygons")) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.set_tile_physics", "Requires 'tileset_path', 'atlas_coords', and 'polygons'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	int sid = (int)p_args.get("source_id", 0);
	if (!ts->has_source(sid)) {
		return AuthoringOpResult::failure("SOURCE_NOT_FOUND", vformat("%d", sid), vformat("TileSet has no source_id %d.", sid));
	}
	Ref<TileSetAtlasSource> atlas = ts->get_source(sid);
	if (atlas.is_null()) {
		return AuthoringOpResult::failure("INVALID_SOURCE_TYPE", vformat("%d", sid), "Source is not a TileSetAtlasSource.");
	}

	Vector2i coords;
	if (!parse_vec2i(p_args["atlas_coords"], coords)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "atlas_coords", "'atlas_coords' must be [x, y].");
	}
	int alt = (int)p_args.get("alternative_tile", 0);
	if (!atlas->has_tile(coords)) {
		return AuthoringOpResult::failure("TILE_NOT_FOUND", vformat("%d,%d", coords.x, coords.y), "Tile does not exist in atlas source.");
	}

	int physics_layer = MAX(0, (int)p_args.get("physics_layer", 0));
	while (ts->get_physics_layers_count() <= physics_layer) {
		ts->add_physics_layer();
	}

	TileData *td = atlas->get_tile_data(coords, alt);
	if (!td) {
		return AuthoringOpResult::failure("TILE_NOT_FOUND", vformat("%d,%d:%d", coords.x, coords.y, alt), "TileData not found.");
	}

	if (p_args["polygons"].get_type() != Variant::ARRAY) {
		return AuthoringOpResult::failure("INVALID_ARGS", "polygons", "'polygons' must be an array.");
	}
	Array polygons = p_args["polygons"];
	td->set_collision_polygons_count(physics_layer, polygons.size());

	for (int i = 0; i < polygons.size(); i++) {
		Vector<Vector2> pts;
		bool one_way = false;
		float one_way_margin = 1.0f;

		if (polygons[i].get_type() == Variant::DICTIONARY) {
			Dictionary pd = polygons[i];
			if (!parse_polygon_points(pd.get("points", Variant()), pts)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("polygons[%d].points", i), "Each polygon requires at least 3 [x, y] points.");
			}
			one_way = (bool)pd.get("one_way", false);
			one_way_margin = (float)(double)pd.get("one_way_margin", 1.0);
		} else {
			if (!parse_polygon_points(polygons[i], pts)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("polygons[%d]", i), "Each polygon requires at least 3 [x, y] points.");
			}
		}

		td->set_collision_polygon_points(physics_layer, i, pts);
		td->set_collision_polygon_one_way(physics_layer, i, one_way);
		td->set_collision_polygon_one_way_margin(physics_layer, i, one_way_margin);
	}

	if (p_args.has("linear_velocity")) {
		Vector2 lv;
		if (parse_vec2(p_args["linear_velocity"], lv)) {
			td->set_constant_linear_velocity(physics_layer, lv);
		}
	}
	if (p_args.has("angular_velocity")) {
		td->set_constant_angular_velocity(physics_layer, (real_t)(double)p_args["angular_velocity"]);
	}

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["source_id"] = sid;
	out["atlas_coords"] = vec2i_to_array(coords);
	out["alternative_tile"] = alt;
	out["physics_layer"] = physics_layer;
	out["polygons_count"] = td->get_collision_polygons_count(physics_layer);
	return AuthoringOpResult::success(out);
#endif
}

static AuthoringOpResult cmd_tileset_set_tile_navigation(const Dictionary &p_args, AuthoringContext &p_ctx) {
#ifdef NAVIGATION_2D_DISABLED
	return AuthoringOpResult::failure("UNSUPPORTED", "tileset.set_tile_navigation", "2D navigation is disabled in this build.");
#else
	String tileset_path = p_args.get("tileset_path", p_args.get("path", ""));
	if (tileset_path.is_empty() || !p_args.has("atlas_coords")) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tileset.set_tile_navigation", "Requires 'tileset_path' and 'atlas_coords'.");
	}

	String ts_res_path, ts_abs_path;
	AuthoringOpResult load_err;
	Ref<TileSet> ts = load_tileset(p_ctx, tileset_path, ts_res_path, ts_abs_path, load_err);
	if (ts.is_null()) {
		return load_err;
	}

	int sid = (int)p_args.get("source_id", 0);
	if (!ts->has_source(sid)) {
		return AuthoringOpResult::failure("SOURCE_NOT_FOUND", vformat("%d", sid), vformat("TileSet has no source_id %d.", sid));
	}
	Ref<TileSetAtlasSource> atlas = ts->get_source(sid);
	if (atlas.is_null()) {
		return AuthoringOpResult::failure("INVALID_SOURCE_TYPE", vformat("%d", sid), "Source is not a TileSetAtlasSource.");
	}

	Vector2i coords;
	if (!parse_vec2i(p_args["atlas_coords"], coords)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "atlas_coords", "'atlas_coords' must be [x, y].");
	}
	int alt = (int)p_args.get("alternative_tile", 0);
	if (!atlas->has_tile(coords)) {
		return AuthoringOpResult::failure("TILE_NOT_FOUND", vformat("%d,%d", coords.x, coords.y), "Tile does not exist in atlas source.");
	}

	int nav_layer = MAX(0, (int)p_args.get("navigation_layer", 0));
	while (ts->get_navigation_layers_count() <= nav_layer) {
		ts->add_navigation_layer();
	}

	TileData *td = atlas->get_tile_data(coords, alt);
	if (!td) {
		return AuthoringOpResult::failure("TILE_NOT_FOUND", vformat("%d,%d:%d", coords.x, coords.y, alt), "TileData not found.");
	}

	Ref<NavigationPolygon> nav_poly;
	nav_poly.instantiate();
	nav_poly->set_agent_radius(0.0f);

	if (p_args.has("outlines") && p_args["outlines"].get_type() == Variant::ARRAY) {
		Array outlines = p_args["outlines"];
		for (int i = 0; i < outlines.size(); i++) {
			Vector<Vector2> pts;
			if (!parse_polygon_points(outlines[i], pts)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("outlines[%d]", i), "Each outline must have at least 3 [x, y] points.");
			}
			nav_poly->add_outline(pts);
		}
	} else if (p_args.has("polygon")) {
		Vector<Vector2> pts;
		if (!parse_polygon_points(p_args["polygon"], pts)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "polygon", "'polygon' must have at least 3 [x, y] points.");
		}
		nav_poly->add_outline(pts);
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "outlines", "Requires 'outlines' (array of rings) or 'polygon' (single ring).");
	}

#ifndef DISABLE_DEPRECATED
	nav_poly->make_polygons_from_outlines();
#endif
	td->set_navigation_polygon(nav_layer, nav_poly);

	Error err = save_tileset(p_ctx, ts, ts_res_path, ts_abs_path);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", ts_res_path, vformat("Failed to save TileSet (err=%d).", (int)err));
	}

	Dictionary out;
	out["tileset_path"] = ts_res_path;
	out["source_id"] = sid;
	out["atlas_coords"] = vec2i_to_array(coords);
	out["alternative_tile"] = alt;
	out["navigation_layer"] = nav_layer;
	out["vertex_count"] = nav_poly->get_vertices().size();
	out["polygon_count"] = nav_poly->get_polygon_count();
	return AuthoringOpResult::success(out);
#endif
}

static TileMapLayer *find_tilemap_layer(SceneHandle &p_handle, const String &p_node_path, AuthoringOpResult &r_err) {
	Node *node = resolve_node_in_scene(p_handle.root, p_node_path);
	if (!node) {
		r_err = AuthoringOpResult::failure("NODE_NOT_FOUND", p_node_path, vformat("Node not found in scene '%s': %s", p_handle.res_path, p_node_path));
		return nullptr;
	}
	TileMapLayer *layer = Object::cast_to<TileMapLayer>(node);
	if (!layer) {
		r_err = AuthoringOpResult::failure("INVALID_NODE_TYPE", p_node_path, vformat("Node '%s' is '%s', expected TileMapLayer.", p_node_path, node->get_class()));
		return nullptr;
	}
	return layer;
}

static bool read_flat_int_arg(const Variant &p_v, int &r_out) {
	const Variant::Type t = p_v.get_type();
	if (t == Variant::INT) {
		r_out = (int)(int64_t)p_v;
		return true;
	}
	if (t == Variant::FLOAT) {
		const double d = (double)p_v;
		if (Math::is_finite(d) && Math::floor(d) == d) {
			r_out = (int)(int64_t)d;
			return true;
		}
	}
	return false;
}

static AuthoringOpResult cmd_tilemap_set_cells(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	const bool has_cells = p_args.has("cells") && p_args["cells"].get_type() != Variant::NIL;
	const bool has_cells_flat = p_args.has("cells_flat") && p_args["cells_flat"].get_type() != Variant::NIL;
	if (scene_path.is_empty() || (!has_cells && !has_cells_flat)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tilemap.set_cells", "Requires 'scene_path' and either 'cells' or 'cells_flat' array.");
	}
	if (has_cells && p_args["cells"].get_type() != Variant::ARRAY) {
		return AuthoringOpResult::failure("INVALID_ARGS", "cells", "'cells' must be an array of cell objects.");
	}
	if (has_cells_flat) {
		const Variant::Type ft = p_args["cells_flat"].get_type();
		if (ft != Variant::ARRAY && ft != Variant::PACKED_INT32_ARRAY && ft != Variant::PACKED_INT64_ARRAY) {
			return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", "'cells_flat' must be an integer array with stride 6 [x, y, source_id, atlas_x, atlas_y, alt_tile, ...].");
		}
	}

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	TileMapLayer *layer = find_tilemap_layer(handle, node_path, err_res);
	if (!layer) {
		return err_res;
	}

	if (p_args.has("tileset_path")) {
		String ts_res, ts_abs;
		Ref<TileSet> ts = load_tileset(p_ctx, String(p_args["tileset_path"]), ts_res, ts_abs, err_res);
		if (ts.is_null()) {
			return err_res;
		}
		layer->set_tile_set(ts);
	}

	int set_count = 0;

	if (has_cells_flat) {
		const Variant &flat_v = p_args["cells_flat"];
		if (flat_v.get_type() == Variant::PACKED_INT32_ARRAY) {
			PackedInt32Array flat = flat_v;
			if ((flat.size() % 6) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 6 [x, y, source_id, atlas_x, atlas_y, alt_tile].", flat.size()));
			}
			const int32_t *ptr = flat.ptr();
			const int count = flat.size() / 6;
			for (int i = 0; i < count; i++) {
				const int base = i * 6;
				const Vector2i pos(ptr[base + 0], ptr[base + 1]);
				const int source_id = ptr[base + 2];
				if (source_id == TileSet::INVALID_SOURCE) {
					layer->erase_cell(pos);
				} else {
					layer->set_cell(pos, source_id, Vector2i(ptr[base + 3], ptr[base + 4]), ptr[base + 5]);
				}
				set_count++;
			}
		} else if (flat_v.get_type() == Variant::PACKED_INT64_ARRAY) {
			PackedInt64Array flat = flat_v;
			if ((flat.size() % 6) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 6 [x, y, source_id, atlas_x, atlas_y, alt_tile].", flat.size()));
			}
			const int64_t *ptr = flat.ptr();
			const int count = flat.size() / 6;
			for (int i = 0; i < count; i++) {
				const int base = i * 6;
				const Vector2i pos((int)ptr[base + 0], (int)ptr[base + 1]);
				const int source_id = (int)ptr[base + 2];
				if (source_id == TileSet::INVALID_SOURCE) {
					layer->erase_cell(pos);
				} else {
					layer->set_cell(pos, source_id, Vector2i((int)ptr[base + 3], (int)ptr[base + 4]), (int)ptr[base + 5]);
				}
				set_count++;
			}
		} else {
			Array flat = flat_v;
			if ((flat.size() % 6) != 0) {
				return AuthoringOpResult::failure("INVALID_ARGS", "cells_flat", vformat("'cells_flat' length (%d) must be a multiple of 6 [x, y, source_id, atlas_x, atlas_y, alt_tile].", flat.size()));
			}
			const int count = flat.size() / 6;
			for (int i = 0; i < count; i++) {
				const int base = i * 6;
				int x = 0, y = 0, source_id = 0, ax = 0, ay = 0, alt = 0;
				if (!read_flat_int_arg(flat[base + 0], x) ||
						!read_flat_int_arg(flat[base + 1], y) ||
						!read_flat_int_arg(flat[base + 2], source_id) ||
						!read_flat_int_arg(flat[base + 3], ax) ||
						!read_flat_int_arg(flat[base + 4], ay) ||
						!read_flat_int_arg(flat[base + 5], alt)) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells_flat[%d]", base), "All elements of 'cells_flat' must be integers.");
				}
				const Vector2i pos(x, y);
				if (source_id == TileSet::INVALID_SOURCE) {
					layer->erase_cell(pos);
				} else {
					layer->set_cell(pos, source_id, Vector2i(ax, ay), alt);
				}
				set_count++;
			}
		}
	}

	if (has_cells) {
		Array cells = p_args["cells"];
		for (int i = 0; i < cells.size(); i++) {
			if (cells[i].get_type() != Variant::DICTIONARY) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d]", i), "Each cell entry must be an object {pos, source_id, atlas_coords, alternative_tile}.");
			}
			Dictionary cd = cells[i];
			Vector2i pos;
			if (!parse_vec2i(cd.get("pos", Variant()), pos)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d].pos", i), "Cell 'pos' must be [x, y].");
			}
			int source_id = cd.has("source_id") ? (int)cd["source_id"] : 0;
			if (source_id == TileSet::INVALID_SOURCE) {
				layer->erase_cell(pos);
			} else {
				Vector2i atlas_coords(0, 0);
				if (cd.has("atlas_coords") && !parse_vec2i(cd["atlas_coords"], atlas_coords)) {
					return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d].atlas_coords", i), "Cell 'atlas_coords' must be [ax, ay].");
				}
				int alt = (int)cd.get("alternative_tile", 0);
				layer->set_cell(pos, source_id, atlas_coords, alt);
			}
			set_count++;
		}
	}

	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["set_count"] = set_count;
	out["total_used_cells"] = layer->get_used_cells().size();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tilemap_fill_rect(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tilemap.fill_rect", "Requires 'scene_path'.");
	}

	Rect2i rect;
	if (p_args.has("rect")) {
		if (!parse_rect2i(p_args["rect"], rect)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "rect", "'rect' must be {x, y, w, h} or [x, y, w, h].");
		}
	} else if (p_args.has("from") && p_args.has("to")) {
		Vector2i from_c, to_c;
		if (!parse_vec2i(p_args["from"], from_c) || !parse_vec2i(p_args["to"], to_c)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "from/to", "'from' and 'to' must be [x, y].");
		}
		Vector2i lo(MIN(from_c.x, to_c.x), MIN(from_c.y, to_c.y));
		Vector2i hi(MAX(from_c.x, to_c.x), MAX(from_c.y, to_c.y));
		rect = Rect2i(lo, hi - lo + Vector2i(1, 1));
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "rect", "Requires 'rect' or 'from'+'to'.");
	}

	int source_id = (int)p_args.get("source_id", 0);
	Vector2i atlas_coords(0, 0);
	if (p_args.has("atlas_coords") && !parse_vec2i(p_args["atlas_coords"], atlas_coords)) {
		return AuthoringOpResult::failure("INVALID_ARGS", "atlas_coords", "'atlas_coords' must be [ax, ay].");
	}
	int alt = (int)p_args.get("alternative_tile", 0);
	bool hollow = p_args.get("hollow", false);

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	TileMapLayer *layer = find_tilemap_layer(handle, node_path, err_res);
	if (!layer) {
		return err_res;
	}

	int filled = 0;
	int x0 = rect.position.x;
	int y0 = rect.position.y;
	int x1 = rect.position.x + rect.size.x - 1;
	int y1 = rect.position.y + rect.size.y - 1;
	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			if (hollow && x > x0 && x < x1 && y > y0 && y < y1) {
				continue;
			}
			if (source_id == TileSet::INVALID_SOURCE) {
				layer->erase_cell(Vector2i(x, y));
			} else {
				layer->set_cell(Vector2i(x, y), source_id, atlas_coords, alt);
			}
			filled++;
		}
	}

	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["filled_count"] = filled;
	out["total_used_cells"] = layer->get_used_cells().size();
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tilemap_clear(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tilemap.clear", "Requires 'scene_path'.");
	}

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	TileMapLayer *layer = find_tilemap_layer(handle, node_path, err_res);
	if (!layer) {
		return err_res;
	}

	int before = layer->get_used_cells().size();
	if (p_args.has("rect")) {
		Rect2i rect;
		if (!parse_rect2i(p_args["rect"], rect)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "rect", "'rect' must be {x, y, w, h} or [x, y, w, h].");
		}
		for (int y = rect.position.y; y < rect.position.y + rect.size.y; y++) {
			for (int x = rect.position.x; x < rect.position.x + rect.size.x; x++) {
				layer->erase_cell(Vector2i(x, y));
			}
		}
	} else {
		layer->clear();
	}

	int after = layer->get_used_cells().size();
	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["cleared_count"] = MAX(0, before - after);
	out["remaining_used_cells"] = after;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tilemap_paint_terrain(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty() || !p_args.has("terrain")) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tilemap.paint_terrain", "Requires 'scene_path' and 'terrain'.");
	}

	String mode = String(p_args.get("mode", "connect")).to_lower().strip_edges();
	if (mode != "connect" && mode != "path" && mode != "rect") {
		return AuthoringOpResult::failure("INVALID_ARGS", "mode", "Expected 'mode' to be 'connect', 'path', or 'rect'.");
	}

	Vector<Vector2i> to_paint;
	if (mode == "rect" || (p_args.has("rect") && !p_args.has("cells"))) {
		Rect2i rect;
		if (!parse_rect2i(p_args.get("rect", Variant()), rect)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "rect", "'rect' must be {x, y, w, h} or [x, y, w, h].");
		}
		for (int y = rect.position.y; y < rect.position.y + rect.size.y; y++) {
			for (int x = rect.position.x; x < rect.position.x + rect.size.x; x++) {
				to_paint.push_back(Vector2i(x, y));
			}
		}
	} else if (p_args.has("cells") && p_args["cells"].get_type() == Variant::ARRAY) {
		Array cells = p_args["cells"];
		for (int i = 0; i < cells.size(); i++) {
			Vector2i pt;
			if (!parse_vec2i(cells[i], pt)) {
				return AuthoringOpResult::failure("INVALID_ARGS", vformat("cells[%d]", i), "Each cell coordinate must be [x, y].");
			}
			to_paint.push_back(pt);
		}
	} else {
		return AuthoringOpResult::failure("INVALID_ARGS", "cells", "Provide 'cells' (array of [x, y]) or 'rect' ({x, y, w, h}).");
	}

	if (to_paint.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "cells", "No target cells specified for terrain painting.");
	}

	int terrain_set = (int)p_args.get("terrain_set", 0);
	int terrain = (int)p_args["terrain"];
	bool ignore_empty_terrains = p_args.get("ignore_empty_terrains", true);

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	TileMapLayer *layer = find_tilemap_layer(handle, node_path, err_res);
	if (!layer) {
		return err_res;
	}

	Ref<TileSet> tile_set = layer->get_tile_set();
	if (tile_set.is_null()) {
		return AuthoringOpResult::failure("MISSING_TILESET", node_path, "TileMapLayer has no TileSet assigned.");
	}
	if (terrain_set < 0 || terrain_set >= tile_set->get_terrain_sets_count()) {
		return AuthoringOpResult::failure("INVALID_TERRAIN_SET", node_path, vformat("terrain_set %d out of range (count=%d).", terrain_set, tile_set->get_terrain_sets_count()));
	}
	if (terrain >= tile_set->get_terrains_count(terrain_set) || terrain < -1) {
		return AuthoringOpResult::failure("INVALID_TERRAIN", node_path, vformat("terrain %d out of range (count=%d).", terrain, tile_set->get_terrains_count(terrain_set)));
	}

	// Rescued constraint solver logic from TileMapLayerEditorTerrainsPlugin::_draw_terrain_path_or_connect
	// paired with TileMapLayer::terrain_fill_connect / terrain_fill_path.
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_output;
	if (mode == "path") {
		terrain_fill_output = layer->terrain_fill_path(to_paint, terrain_set, terrain, ignore_empty_terrains);
	} else {
		terrain_fill_output = layer->terrain_fill_connect(to_paint, terrain_set, terrain, ignore_empty_terrains);
	}

	HashSet<Vector2i> painted_set;
	for (const Vector2i &coords : to_paint) {
		painted_set.insert(coords);
	}

	Vector<Vector2i> changed_coords;
	for (const KeyValue<Vector2i, TileSet::TerrainsPattern> &kv : terrain_fill_output) {
		bool should_update = painted_set.has(kv.key);
		if (!should_update) {
			TileSet::TerrainsPattern in_map_pattern(*tile_set, terrain_set);
			TileMapCell existing = layer->get_cell(kv.key);
			if (existing.source_id != TileSet::INVALID_SOURCE && tile_set->has_source(existing.source_id)) {
				TileSetAtlasSource *atlas_source = Object::cast_to<TileSetAtlasSource>(*tile_set->get_source(existing.source_id));
				if (atlas_source) {
					TileData *td = atlas_source->get_tile_data(existing.get_atlas_coords(), existing.alternative_tile);
					if (td && td->get_terrain_set() == terrain_set) {
						in_map_pattern = td->get_terrains_pattern();
					}
				}
			}
			if (in_map_pattern != kv.value) {
				should_update = true;
			}
		}

		if (should_update) {
			TileMapCell resolved = tile_set->get_random_tile_from_terrains_pattern(terrain_set, kv.value);
			layer->set_cell(kv.key, resolved.source_id, resolved.get_atlas_coords(), resolved.alternative_tile);
			changed_coords.push_back(kv.key);
		}
	}

	// Sort deterministically for clean output.
	std::sort(changed_coords.ptrw(), changed_coords.ptrw() + changed_coords.size(), [](const Vector2i &a, const Vector2i &b) {
		return a.y != b.y ? a.y < b.y : a.x < b.x;
	});

	Array resolved_cells;
	for (const Vector2i &c : changed_coords) {
		Dictionary entry;
		entry["pos"] = vec2i_to_array(c);
		entry["source_id"] = layer->get_cell_source_id(c);
		entry["atlas_coords"] = vec2i_to_array(layer->get_cell_atlas_coords(c));
		entry["alternative_tile"] = layer->get_cell_alternative_tile(c);
		resolved_cells.push_back(entry);
	}

	Error err = save_scene_handle(p_ctx, handle);
	if (err != OK) {
		return AuthoringOpResult::failure("SAVE_FAILED", handle.res_path, vformat("Failed to save scene (err=%d).", (int)err));
	}

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["mode"] = mode;
	out["terrain_set"] = terrain_set;
	out["terrain"] = terrain;
	out["placed_count"] = resolved_cells.size();
	out["total_used_cells"] = layer->get_used_cells().size();
	out["cells"] = resolved_cells;
	return AuthoringOpResult::success(out);
}

static AuthoringOpResult cmd_tilemap_get_cells(const Dictionary &p_args, AuthoringContext &p_ctx) {
	String scene_path = p_args.get("scene_path", "");
	String node_path = p_args.get("node_path", ".");
	if (scene_path.is_empty()) {
		return AuthoringOpResult::failure("INVALID_ARGS", "tilemap.get_cells", "Requires 'scene_path'.");
	}

	bool has_filter_rect = false;
	Rect2i filter_rect;
	if (p_args.has("rect")) {
		if (!parse_rect2i(p_args["rect"], filter_rect)) {
			return AuthoringOpResult::failure("INVALID_ARGS", "rect", "'rect' must be {x, y, w, h} or [x, y, w, h].");
		}
		has_filter_rect = true;
	}

	SceneHandle handle;
	AuthoringOpResult err_res;
	if (!open_scene_for_edit(p_ctx, scene_path, handle, err_res)) {
		return err_res;
	}

	TileMapLayer *layer = find_tilemap_layer(handle, node_path, err_res);
	if (!layer) {
		return err_res;
	}

	TypedArray<Vector2i> used = layer->get_used_cells();
	Vector<Vector2i> coords;
	coords.reserve(used.size());
	for (int i = 0; i < used.size(); i++) {
		Vector2i c = used[i];
		if (has_filter_rect && !filter_rect.has_point(c)) {
			continue;
		}
		coords.push_back(c);
	}

	std::sort(coords.ptrw(), coords.ptrw() + coords.size(), [](const Vector2i &a, const Vector2i &b) {
		return a.y != b.y ? a.y < b.y : a.x < b.x;
	});

	Array cells_out;
	for (const Vector2i &c : coords) {
		Dictionary entry;
		entry["pos"] = vec2i_to_array(c);
		entry["source_id"] = layer->get_cell_source_id(c);
		entry["atlas_coords"] = vec2i_to_array(layer->get_cell_atlas_coords(c));
		entry["alternative_tile"] = layer->get_cell_alternative_tile(c);
		cells_out.push_back(entry);
	}

	Rect2i used_rect = layer->get_used_rect();
	Dictionary used_rect_dict;
	used_rect_dict["x"] = used_rect.position.x;
	used_rect_dict["y"] = used_rect.position.y;
	used_rect_dict["w"] = used_rect.size.x;
	used_rect_dict["h"] = used_rect.size.y;

	Dictionary out;
	out["scene_path"] = handle.res_path;
	out["node_path"] = node_path;
	out["count"] = cells_out.size();
	out["used_rect"] = used_rect_dict;
	out["cells"] = cells_out;
	return AuthoringOpResult::success(out);
}

} // namespace TileMapServiceInternal

Vector<AuthoringCommandSpec> TileMapService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	Dictionary vec2i_schema = array_prop(integer_prop(), "2D integer coordinate [x, y].");
	Dictionary vec2_schema = array_prop(number_prop(), "2D floating-point coordinate [x, y].");
	Dictionary poly_schema = array_prop(vec2_schema, "Polygon points [[x, y], ...].");

	// 1. tileset.create
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.create";
		s.summary = "Create a TileSet resource (.tres) with declarative shape, layers, and terrain sets.";
		s.mutates_project = true;
		Dictionary props;
		props["path"] = string_prop("Target res:// path for the .tres TileSet resource.");
		props["tile_size"] = vec2i_schema;
		Array shapes;
		shapes.push_back("square");
		shapes.push_back("isometric");
		shapes.push_back("half_offset_square");
		shapes.push_back("hexagon");
		props["tile_shape"] = string_prop("Tile shape.", shapes);
		props["tile_layout"] = string_prop("Tile layout (stacked, stacked_offset, stairs_right, stairs_down, diamond_right, diamond_down).");
		props["tile_offset_axis"] = string_prop("Tile offset axis (horizontal or vertical).");
		props["physics_layers"] = any_prop("Physics layer count (int) or array of {collision_layer, collision_mask, collision_priority}.");
		props["navigation_layers"] = any_prop("Navigation layer count (int) or array of {layers}.");
		props["occlusion_layers"] = any_prop("Occlusion layer count (int) or array of {light_mask, sdf_collision}.");
		props["terrain_sets"] = array_prop(object(), "Optional terrain set definitions [{mode, terrains:[{name, color}]}].");
		props["custom_data_layers"] = array_prop(object(), "Optional custom data layers [{name, type}].");
		s.args_schema = object(props, req("path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 2. tileset.auto_slice_atlas
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.auto_slice_atlas";
		s.summary = "Add or update a TileSetAtlasSource from a texture and auto-create tiles for every non-transparent cell.";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["texture_path"] = string_prop("res:// path to the source Texture2D/image.");
		props["source_id"] = integer_prop("Optional source ID override (-1 for next available).");
		props["source_name"] = string_prop("Optional atlas source name.");
		props["texture_region_size"] = vec2i_schema;
		props["margins"] = vec2i_schema;
		props["separation"] = vec2i_schema;
		props["alpha_threshold"] = number_prop("Minimum alpha (0.0..1.0) to treat a pixel as opaque (default 0.0).");
		props["use_texture_padding"] = boolean_prop("Enable texture padding (default true).");
		props["replace_existing_tiles"] = boolean_prop("Clear existing tiles in the source before slicing (default false).");
		s.args_schema = object(props, req("tileset_path", "texture_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 3. tileset.prune_empty_tiles
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.prune_empty_tiles";
		s.summary = "Remove tiles whose texture regions are fully transparent (or outside texture bounds).";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["source_id"] = integer_prop("Optional source ID (omit to prune all atlas sources).");
		props["alpha_threshold"] = number_prop("Alpha threshold (default 0.0).");
		props["remove_outside_texture"] = boolean_prop("Also remove tiles outside texture bounds (default true).");
		s.args_schema = object(props, req("tileset_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 4. tileset.merge_atlases
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.merge_atlases";
		s.summary = "Merge multiple TileSetAtlasSource entries into a single packed atlas texture and TileSetAtlasSource.";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["output_texture_path"] = string_prop("res:// output PNG path for the merged atlas texture.");
		props["source_ids"] = array_prop(integer_prop(), "Source IDs to merge (omit to merge all atlas sources).");
		props["max_columns"] = integer_prop("Wrap to next row after this many columns (default 20).");
		props["delete_originals"] = boolean_prop("Remove original atlas sources and add coordinate tile proxies (default false).");
		props["merged_source_name"] = string_prop("Optional name for the merged atlas source.");
		s.args_schema = object(props, req("tileset_path", "output_texture_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 5. tileset.configure_terrains
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.configure_terrains";
		s.summary = "Declaratively configure terrain sets, named terrains, and per-tile terrain & peering bit assignments.";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["terrain_sets"] = array_prop(object(), "Terrain set definitions [{index?, mode, terrains:[{index?, name, color?}]}].");
		props["tile_assignments"] = array_prop(object(), "Per-tile terrain assignments [{source_id, atlas_coords:[x,y], alternative_tile?, terrain_set, terrain, peering_bits:{top_side,...}}].");
		s.args_schema = object(props, req("tileset_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 6. tileset.set_tile_physics
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.set_tile_physics";
		s.summary = "Assign declarative collision polygons to a specific atlas tile on a physics layer.";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["source_id"] = integer_prop("Atlas source ID (default 0).");
		props["atlas_coords"] = vec2i_schema;
		props["alternative_tile"] = integer_prop("Alternative tile ID (default 0).");
		props["physics_layer"] = integer_prop("Physics layer index (default 0).");
		props["polygons"] = array_prop(any_prop(), "Array of polygons ([[x,y],...] or {points:[[x,y],...], one_way?, one_way_margin?}).");
		props["linear_velocity"] = vec2_schema;
		props["angular_velocity"] = number_prop("Constant angular velocity.");
		s.args_schema = object(props, req("tileset_path", "atlas_coords", "polygons"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 7. tileset.set_tile_navigation
	{
		AuthoringCommandSpec s;
		s.cmd = "tileset.set_tile_navigation";
		s.summary = "Assign declarative navigation polygon outlines to a specific atlas tile on a navigation layer.";
		s.mutates_project = true;
		Dictionary props;
		props["tileset_path"] = string_prop("Path to the TileSet .tres resource.");
		props["source_id"] = integer_prop("Atlas source ID (default 0).");
		props["atlas_coords"] = vec2i_schema;
		props["alternative_tile"] = integer_prop("Alternative tile ID (default 0).");
		props["navigation_layer"] = integer_prop("Navigation layer index (default 0).");
		props["outlines"] = array_prop(poly_schema, "Array of polygon outlines [[[x,y],...], ...].");
		props["polygon"] = poly_schema;
		s.args_schema = object(props, req("tileset_path", "atlas_coords"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 8. tilemap.set_cells
	{
		AuthoringCommandSpec s;
		s.cmd = "tilemap.set_cells";
		s.summary = "Set cells on a TileMapLayer node inside a .tscn declaratively (no hand-crafted binary tile_map_data).";
		s.mutates_project = true;
		Dictionary cell_props;
		cell_props["pos"] = vec2i_schema;
		cell_props["source_id"] = integer_prop("Source ID (-1 erases the cell).");
		cell_props["atlas_coords"] = vec2i_schema;
		cell_props["alternative_tile"] = integer_prop("Alternative tile ID (default 0).");
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the TileMapLayer inside the scene (default '.').");
		props["cells"] = array_prop(object(cell_props, req("pos")), "List of cells to place or erase (optional if 'cells_flat' is provided).");
		props["cells_flat"] = array_prop(integer_prop(), "Optional flat packed integer array of cells [x, y, source_id, atlas_x, atlas_y, alt_tile, ...] (stride 6).");
		props["tileset_path"] = string_prop("Optional TileSet .tres path to assign to the TileMapLayer.");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 9. tilemap.fill_rect
	{
		AuthoringCommandSpec s;
		s.cmd = "tilemap.fill_rect";
		s.summary = "Fill a rectangular region of cells on a TileMapLayer node inside a .tscn.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the TileMapLayer (default '.').");
		props["rect"] = any_prop("Rectangle {x, y, w, h} or [x, y, w, h].");
		props["from"] = vec2i_schema;
		props["to"] = vec2i_schema;
		props["source_id"] = integer_prop("Source ID (default 0; -1 erases).");
		props["atlas_coords"] = vec2i_schema;
		props["alternative_tile"] = integer_prop("Alternative tile ID (default 0).");
		props["hollow"] = boolean_prop("Fill only the perimeter border (default false).");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 10. tilemap.clear
	{
		AuthoringCommandSpec s;
		s.cmd = "tilemap.clear";
		s.summary = "Clear all cells (or a rectangular sub-region) on a TileMapLayer node inside a .tscn.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the TileMapLayer (default '.').");
		props["rect"] = any_prop("Optional rectangle {x, y, w, h} or [x, y, w, h] to clear.");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 11. tilemap.paint_terrain
	{
		AuthoringCommandSpec s;
		s.cmd = "tilemap.paint_terrain";
		s.summary = "Run Godot's terrain/autotile constraint solver over cells or a rect on a TileMapLayer and save the .tscn.";
		s.mutates_project = true;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the TileMapLayer (default '.').");
		Array modes;
		modes.push_back("connect");
		modes.push_back("path");
		modes.push_back("rect");
		props["mode"] = string_prop("Terrain paint mode: connect, path, or rect (default connect).", modes);
		props["cells"] = array_prop(vec2i_schema, "Cell coordinates [[x, y], ...] for connect/path modes.");
		props["rect"] = any_prop("Rectangle {x, y, w, h} or [x, y, w, h] for rect mode.");
		props["terrain_set"] = integer_prop("Terrain set index (default 0).");
		props["terrain"] = integer_prop("Terrain index (-1 erases terrain).");
		props["ignore_empty_terrains"] = boolean_prop("Ignore empty neighbor peering bits (default true).");
		s.args_schema = object(props, req("scene_path", "terrain"));
		s.result_schema = object();
		specs.push_back(s);
	}

	// 12. tilemap.get_cells
	{
		AuthoringCommandSpec s;
		s.cmd = "tilemap.get_cells";
		s.summary = "Decode opaque binary tile_map_data from a TileMapLayer into legible JSON cell records.";
		s.mutates_project = false;
		Dictionary props;
		props["scene_path"] = string_prop("res:// path to the .tscn scene.");
		props["node_path"] = string_prop("Node path to the TileMapLayer (default '.').");
		props["rect"] = any_prop("Optional rectangle filter {x, y, w, h} or [x, y, w, h].");
		s.args_schema = object(props, req("scene_path"));
		s.result_schema = object();
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult TileMapService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace TileMapServiceInternal;

	if (p_cmd == "tileset.create") {
		return cmd_tileset_create(p_args, p_ctx);
	} else if (p_cmd == "tileset.auto_slice_atlas") {
		return cmd_tileset_auto_slice_atlas(p_args, p_ctx);
	} else if (p_cmd == "tileset.prune_empty_tiles") {
		return cmd_tileset_prune_empty_tiles(p_args, p_ctx);
	} else if (p_cmd == "tileset.merge_atlases") {
		return cmd_tileset_merge_atlases(p_args, p_ctx);
	} else if (p_cmd == "tileset.configure_terrains") {
		return cmd_tileset_configure_terrains(p_args, p_ctx);
	} else if (p_cmd == "tileset.set_tile_physics") {
		return cmd_tileset_set_tile_physics(p_args, p_ctx);
	} else if (p_cmd == "tileset.set_tile_navigation") {
		return cmd_tileset_set_tile_navigation(p_args, p_ctx);
	} else if (p_cmd == "tilemap.set_cells") {
		return cmd_tilemap_set_cells(p_args, p_ctx);
	} else if (p_cmd == "tilemap.fill_rect") {
		return cmd_tilemap_fill_rect(p_args, p_ctx);
	} else if (p_cmd == "tilemap.clear") {
		return cmd_tilemap_clear(p_args, p_ctx);
	} else if (p_cmd == "tilemap.paint_terrain") {
		return cmd_tilemap_paint_terrain(p_args, p_ctx);
	} else if (p_cmd == "tilemap.get_cells") {
		return cmd_tilemap_get_cells(p_args, p_ctx);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("TileMapService does not handle command '%s'.", p_cmd));
}

void register_tilemap_service() {
	AuthoringServiceRegistry::register_service(memnew(TileMapService));
}
