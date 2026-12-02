/**************************************************************************/
/*  rig_service.cpp                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/

#include "rig_service.h"

#include "authoring/core/authoring_session.h"
#include "core/config/engine.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "core/string/regex.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/local_vector.h"
#include "editor/import/3d/post_import_plugin_skeleton_renamer.h"
#include "editor/import/3d/post_import_plugin_skeleton_rest_fixer.h"
#include "editor/import/3d/post_import_plugin_skeleton_track_organizer.h"
#include "scene/2d/skeleton_2d.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/3d/physics/collision_shape_3d.h"
#include "scene/3d/physics/physical_bone_3d.h"
#include "scene/3d/physics/physical_bone_simulator_3d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/3d/capsule_shape_3d.h"
#include "scene/resources/3d/skin.h"
#include "scene/resources/bone_map.h"
#include "scene/resources/packed_scene.h"
#include "scene/resources/skeleton_profile.h"

namespace rig_svc_detail {

static String to_res_path_safe(const AuthoringContext &p_ctx, const String &p_path) {
	if (p_path.is_empty()) {
		return String();
	}
	if (p_ctx.session) {
		return p_ctx.session->to_res_path(p_path);
	}
	return p_path;
}

static void record_file_write(AuthoringContext &p_ctx, const String &p_path) {
	if (p_ctx.session && !p_path.is_empty()) {
		p_ctx.session->transaction().record_file_mutation(p_path);
		String res_p = p_ctx.session->to_res_path(p_path);
		if (res_p.begins_with("res://")) {
			p_ctx.session->transaction().record_resource_cache_touch(res_p);
		}
	}
}

static void ensure_parent_dir(AuthoringContext &p_ctx, const String &p_res_path) {
	String abs_path = p_ctx.session ? p_ctx.session->resolve_path(p_res_path) : p_res_path;
	String parent_dir = abs_path.get_base_dir();
	if (!parent_dir.is_empty() && !DirAccess::dir_exists_absolute(parent_dir)) {
		DirAccess::make_dir_recursive_absolute(parent_dir);
		if (p_ctx.session) {
			p_ctx.session->transaction().record_dir_creation(parent_dir);
		}
	}
}

static void set_owner_recursive(Node *p_node, Node *p_owner) {
	if (!p_node) {
		return;
	}
	if (p_node != p_owner) {
		p_node->set_owner(p_owner);
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		set_owner_recursive(p_node->get_child(i), p_owner);
	}
}

struct ScopedRigScene {
	AuthoringContext &ctx;
	String res_path;
	Node *root = nullptr;
	bool owned_by_session = false;
	bool attached_to_tree = false;
	bool prev_editor_hint = false;
	Node::ProcessMode prev_process_mode = Node::PROCESS_MODE_INHERIT;

	explicit ScopedRigScene(AuthoringContext &p_ctx) :
			ctx(p_ctx) {}

	~ScopedRigScene() {
		detach_from_tree();
		if (root && !owned_by_session) {
			memdelete(root);
			root = nullptr;
		}
	}

	bool load(const String &p_scene_path, AuthoringOpResult &r_err) {
		res_path = to_res_path_safe(ctx, p_scene_path);
		if (res_path.is_empty()) {
			r_err = AuthoringOpResult::failure("INVALID_ARGS", "scene_path", "scene_path must be non-empty.");
			return false;
		}
		if (ctx.session && ctx.session->has_open_scene(res_path)) {
			root = ctx.session->get_open_scene(res_path);
			owned_by_session = true;
			if (root) {
				return true;
			}
		}

		String abs_path = ctx.session ? ctx.session->resolve_path(res_path) : res_path;
		if (!FileAccess::exists(res_path) && !FileAccess::exists(abs_path)) {
			r_err = AuthoringOpResult::failure("FILE_NOT_FOUND", res_path, vformat("Scene file does not exist: %s", res_path));
			return false;
		}

		Ref<PackedScene> packed = ResourceLoader::load(res_path, "PackedScene", ResourceFormatLoader::CACHE_MODE_IGNORE);
		if (packed.is_null()) {
			r_err = AuthoringOpResult::failure("LOAD_FAILED", res_path, vformat("Failed to load PackedScene: %s", res_path));
			return false;
		}
		root = packed->instantiate(PackedScene::GEN_EDIT_STATE_MAIN);
		if (!root) {
			r_err = AuthoringOpResult::failure("INSTANTIATE_FAILED", res_path, vformat("Failed to instantiate PackedScene: %s", res_path));
			return false;
		}
		root->set_scene_file_path(res_path);
		owned_by_session = false;
		return true;
	}

	void attach_to_tree() {
		if (!root || root->is_inside_tree()) {
			return;
		}
		SceneTree *st = SceneTree::get_singleton();
		if (!st || !st->get_root()) {
			return;
		}
		prev_editor_hint = Engine::get_singleton()->is_editor_hint();
		prev_process_mode = root->get_process_mode();
		Engine::get_singleton()->set_editor_hint(true);
		root->set_process_mode(Node::PROCESS_MODE_DISABLED);
		st->get_root()->add_child(root);
		attached_to_tree = true;
	}

	void detach_from_tree() {
		if (!attached_to_tree || !root) {
			return;
		}
		if (root->get_parent()) {
			root->get_parent()->remove_child(root);
		}
		root->set_process_mode(prev_process_mode);
		Engine::get_singleton()->set_editor_hint(prev_editor_hint);
		attached_to_tree = false;
	}

	Node *find_node(const String &p_node_path) const {
		if (!root) {
			return nullptr;
		}
		if (p_node_path.is_empty() || p_node_path == "." || p_node_path == "/") {
			return root;
		}
		Node *n = root->get_node_or_null(NodePath(p_node_path));
		if (!n && p_node_path.begins_with("/")) {
			String trimmed = p_node_path.substr(1);
			if (trimmed == String(root->get_name())) {
				return root;
			}
			String prefix = String(root->get_name()) + "/";
			if (trimmed.begins_with(prefix)) {
				n = root->get_node_or_null(NodePath(trimmed.substr(prefix.length())));
			}
		}
		return n;
	}

	Error save() {
		if (!root) {
			return ERR_INVALID_DATA;
		}
		if (attached_to_tree) {
			detach_from_tree();
		}
		Ref<PackedScene> out;
		out.instantiate();
		Error err = out->pack(root);
		if (err != OK) {
			return err;
		}
		ensure_parent_dir(ctx, res_path);
		record_file_write(ctx, res_path);
		err = ResourceSaver::save(out, res_path);
		if (err == OK && ctx.session && owned_by_session) {
			ctx.session->mark_scene_dirty(res_path, false);
		}
		return err;
	}
};

// ---- Upstream Skeleton3DEditor ragdoll generator ----
struct RagdollBoneInfo {
	PhysicalBone3D *physical_bone = nullptr;
	Transform3D relative_rest;
};

static PhysicalBone3D *create_physical_bone_node(Skeleton3D *p_skeleton, int p_bone_id, int p_bone_child_id) {
	const Transform3D child_rest = p_skeleton->get_bone_rest(p_bone_child_id);
	const real_t bone_len = child_rest.origin.length();
	const real_t half_height = MAX(bone_len * 0.5, 0.005);
	const real_t radius = MAX(half_height * 0.2, 0.001);

	Ref<CapsuleShape3D> bone_shape_capsule;
	bone_shape_capsule.instantiate();
	bone_shape_capsule->set_height(MAX(half_height * 2.0, radius * 2.0 + 0.001));
	bone_shape_capsule->set_radius(radius);

	CollisionShape3D *bone_shape = memnew(CollisionShape3D);
	bone_shape->set_shape(bone_shape_capsule);
	bone_shape->set_name("CollisionShape3D");

	Transform3D capsule_transform;
	capsule_transform.basis.rows[0] = Vector3(1, 0, 0);
	capsule_transform.basis.rows[1] = Vector3(0, 0, 1);
	capsule_transform.basis.rows[2] = Vector3(0, -1, 0);
	bone_shape->set_transform(capsule_transform);

	Vector3 look_dir = child_rest.origin;
	if (look_dir.is_zero_approx()) {
		look_dir = Vector3(0, 1, 0);
	}
	Vector3 up = Vector3(0, 1, 0);
	if (up.cross(look_dir).is_zero_approx()) {
		up = Vector3(0, 0, 1);
	}

	Transform3D body_transform;
	body_transform.basis = Basis::looking_at(look_dir, up);
	body_transform.origin = body_transform.basis.xform(Vector3(0, 0, -half_height));

	Transform3D joint_transform;
	joint_transform.origin = Vector3(0, 0, half_height);

	PhysicalBone3D *physical_bone = memnew(PhysicalBone3D);
	physical_bone->add_child(bone_shape);
	physical_bone->set_name("Physical Bone " + p_skeleton->get_bone_name(p_bone_id));
	physical_bone->set_body_offset(body_transform);
	physical_bone->set_joint_offset(joint_transform);
	return physical_bone;
}

// ---- Exact upstream BoneMapper auto-mapping algorithm ----
enum BoneSegregation {
	BONE_SEGREGATION_NONE,
	BONE_SEGREGATION_LEFT,
	BONE_SEGREGATION_RIGHT
};

static bool is_match_with_bone_name(const String &p_bone_name, const String &p_word) {
	RegEx re(p_word);
	return re.search(p_bone_name.to_lower()).is_valid();
}

static BoneSegregation guess_bone_segregation(const String &p_bone_name) {
	String fixed_bn = p_bone_name.to_snake_case();

	LocalVector<String> left_words;
	left_words.push_back("(?<![a-zA-Z])left");
	left_words.push_back("(?<![a-zA-Z0-9])l(?![a-zA-Z0-9])");

	LocalVector<String> right_words;
	right_words.push_back("(?<![a-zA-Z])right");
	right_words.push_back("(?<![a-zA-Z0-9])r(?![a-zA-Z0-9])");

	for (uint32_t i = 0; i < left_words.size(); i++) {
		RegEx re_l(left_words[i]);
		if (re_l.search(fixed_bn).is_valid()) {
			return BONE_SEGREGATION_LEFT;
		}
		RegEx re_r(right_words[i]);
		if (re_r.search(fixed_bn).is_valid()) {
			return BONE_SEGREGATION_RIGHT;
		}
	}
	return BONE_SEGREGATION_NONE;
}

static int search_bone_by_name(Skeleton3D *p_skeleton, const Vector<String> &p_picklist, BoneSegregation p_segregation = BONE_SEGREGATION_NONE, int p_parent = -1, int p_child = -1, int p_children_count = -1) {
	LocalVector<String> hit_list;
	String shortest = "";

	for (int word_idx = 0; word_idx < p_picklist.size(); word_idx++) {
		hit_list.clear();
		if (p_child == -1) {
			Vector<int> bones_to_process = p_parent == -1 ? p_skeleton->get_parentless_bones() : p_skeleton->get_bone_children(p_parent);
			while (bones_to_process.size() > 0) {
				int idx = bones_to_process[0];
				bones_to_process.erase(idx);
				Vector<int> children = p_skeleton->get_bone_children(idx);
				for (int i = 0; i < children.size(); i++) {
					bones_to_process.push_back(children[i]);
				}

				if (p_children_count == 0 && children.size() > 0) {
					continue;
				}
				if (p_children_count > 0 && children.size() < p_children_count) {
					continue;
				}

				String bn = p_skeleton->get_bone_name(idx);
				if (is_match_with_bone_name(bn, p_picklist[word_idx]) && guess_bone_segregation(bn) == p_segregation) {
					hit_list.push_back(bn);
				}
			}

			if (hit_list.size() > 0) {
				shortest = hit_list[0];
				for (const String &hit : hit_list) {
					if (hit.length() < shortest.length()) {
						shortest = hit;
					}
				}
			}
		} else {
			int idx = p_skeleton->get_bone_parent(p_child);
			while (idx != p_parent && idx >= 0) {
				Vector<int> children = p_skeleton->get_bone_children(idx);
				if (p_children_count == 0 && children.size() > 0) {
					idx = p_skeleton->get_bone_parent(idx);
					continue;
				}
				if (p_children_count > 0 && children.size() < p_children_count) {
					idx = p_skeleton->get_bone_parent(idx);
					continue;
				}

				String bn = p_skeleton->get_bone_name(idx);
				if (is_match_with_bone_name(bn, p_picklist[word_idx]) && guess_bone_segregation(bn) == p_segregation) {
					hit_list.push_back(bn);
				}
				idx = p_skeleton->get_bone_parent(idx);
			}

			if (hit_list.size() > 0) {
				shortest = hit_list[0];
				for (const String &hit : hit_list) {
					if (hit.length() <= shortest.length()) {
						shortest = hit;
					}
				}
			}
		}

		if (!shortest.is_empty()) {
			break;
		}
	}

	if (shortest.is_empty()) {
		return -1;
	}
	return p_skeleton->find_bone(shortest);
}

static void auto_map_humanoid_bones(Skeleton3D *p_skeleton, Ref<BoneMap> &p_bone_map) {
	int bone_idx = -1;
	Vector<String> picklist;
	Vector<int> search_path;

	// 1. Hips
	picklist.push_back("hip");
	picklist.push_back("pelvis");
	picklist.push_back("waist");
	picklist.push_back("torso");
	picklist.push_back("spine");
	int hips = search_bone_by_name(p_skeleton, picklist);
	if (hips == -1) {
		return;
	}
	p_bone_map->_set_skeleton_bone_name("Hips", p_skeleton->get_bone_name(hips));
	picklist.clear();

	// 2. Root
	bone_idx = p_skeleton->get_bone_parent(hips);
	while (bone_idx >= 0) {
		search_path.push_back(bone_idx);
		bone_idx = p_skeleton->get_bone_parent(bone_idx);
	}
	if (search_path.is_empty()) {
		bone_idx = -1;
	} else if (search_path.size() == 1) {
		bone_idx = search_path[0];
	} else {
		bool found = false;
		for (int i = 0; i < search_path.size(); i++) {
			RegEx re("root");
			if (re.search(p_skeleton->get_bone_name(search_path[i]).to_lower()).is_valid()) {
				bone_idx = search_path[i];
				found = true;
				break;
			}
		}
		if (!found) {
			for (int i = 0; i < search_path.size(); i++) {
				if (p_skeleton->get_bone_global_rest(search_path[i]).origin.is_zero_approx()) {
					bone_idx = search_path[i];
					found = true;
					break;
				}
			}
		}
		if (!found) {
			bone_idx = search_path[search_path.size() - 1];
		}
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("Root", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	search_path.clear();

	// 3. Feet
	picklist.push_back("foot");
	picklist.push_back("ankle");
	int left_foot = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips);
	if (left_foot != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftFoot", p_skeleton->get_bone_name(left_foot));
	}
	int right_foot = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips);
	if (right_foot != -1) {
		p_bone_map->_set_skeleton_bone_name("RightFoot", p_skeleton->get_bone_name(right_foot));
	}
	picklist.clear();

	// 3-1. LowerLegs
	picklist.push_back("(low|under).*leg");
	picklist.push_back("knee");
	picklist.push_back("shin");
	picklist.push_back("calf");
	picklist.push_back("leg");
	int left_lower_leg = (left_foot != -1) ? search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips, left_foot) : -1;
	if (left_lower_leg != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftLowerLeg", p_skeleton->get_bone_name(left_lower_leg));
	}
	int right_lower_leg = (right_foot != -1) ? search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips, right_foot) : -1;
	if (right_lower_leg != -1) {
		p_bone_map->_set_skeleton_bone_name("RightLowerLeg", p_skeleton->get_bone_name(right_lower_leg));
	}
	picklist.clear();

	// 3-2. UpperLegs
	picklist.push_back("up.*leg");
	picklist.push_back("thigh");
	picklist.push_back("leg");
	if (left_lower_leg != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips, left_lower_leg);
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftUpperLeg", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	if (right_lower_leg != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips, right_lower_leg);
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("RightUpperLeg", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	picklist.clear();

	// 3-3. Toes
	picklist.push_back("toe");
	picklist.push_back("ball");
	if (left_foot != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, left_foot);
		if (bone_idx == -1) {
			search_path = p_skeleton->get_bone_children(left_foot);
			if (search_path.size() == 1) {
				bone_idx = search_path[0];
			}
			search_path.clear();
		}
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftToes", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	if (right_foot != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, right_foot);
		if (bone_idx == -1) {
			search_path = p_skeleton->get_bone_children(right_foot);
			if (search_path.size() == 1) {
				bone_idx = search_path[0];
			}
			search_path.clear();
		}
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("RightToes", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	picklist.clear();

	// 4. Hands
	picklist.push_back("hand");
	picklist.push_back("wrist");
	picklist.push_back("palm");
	picklist.push_back("fingers");
	int left_hand_or_palm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips, -1, 5);
	if (left_hand_or_palm == -1) {
		left_hand_or_palm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips);
	}
	int left_hand = left_hand_or_palm;
	while (left_hand != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips, left_hand);
		if (bone_idx == -1) {
			break;
		}
		left_hand = bone_idx;
	}
	if (left_hand != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftHand", p_skeleton->get_bone_name(left_hand));
	}
	bone_idx = -1;

	int right_hand_or_palm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips, -1, 5);
	if (right_hand_or_palm == -1) {
		right_hand_or_palm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips);
	}
	int right_hand = right_hand_or_palm;
	while (right_hand != -1) {
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips, right_hand);
		if (bone_idx == -1) {
			break;
		}
		right_hand = bone_idx;
	}
	if (right_hand != -1) {
		p_bone_map->_set_skeleton_bone_name("RightHand", p_skeleton->get_bone_name(right_hand));
	}
	bone_idx = -1;
	picklist.clear();

	// 4-1. Fingers (left & right)
	LocalVector<String> fingers;
	fingers.push_back("thumb|pollex");
	fingers.push_back("index|fore");
	fingers.push_back("middle");
	fingers.push_back("ring");
	fingers.push_back("little|pinkie|pinky");

	auto map_hand_fingers = [&](int p_hand_or_palm, BoneSegregation p_seg, const String &p_prefix) {
		if (p_hand_or_palm == -1) {
			return;
		}
		LocalVector<LocalVector<String>> fmap;
		fmap.resize(5);
		fmap[0].push_back(p_prefix + "ThumbMetacarpal");
		fmap[0].push_back(p_prefix + "ThumbProximal");
		fmap[0].push_back(p_prefix + "ThumbDistal");
		fmap[1].push_back(p_prefix + "IndexProximal");
		fmap[1].push_back(p_prefix + "IndexIntermediate");
		fmap[1].push_back(p_prefix + "IndexDistal");
		fmap[2].push_back(p_prefix + "MiddleProximal");
		fmap[2].push_back(p_prefix + "MiddleIntermediate");
		fmap[2].push_back(p_prefix + "MiddleDistal");
		fmap[3].push_back(p_prefix + "RingProximal");
		fmap[3].push_back(p_prefix + "RingIntermediate");
		fmap[3].push_back(p_prefix + "RingDistal");
		fmap[4].push_back(p_prefix + "LittleProximal");
		fmap[4].push_back(p_prefix + "LittleIntermediate");
		fmap[4].push_back(p_prefix + "LittleDistal");

		int tips_index = -1;
		int thumb_tips_size = 0;
		bool named_found = false;

		for (int i = 0; i < 5; i++) {
			picklist.push_back(fingers[i]);
			int finger = search_bone_by_name(p_skeleton, picklist, p_seg, p_hand_or_palm, -1, 0);
			if (finger != -1) {
				while (finger != p_hand_or_palm && finger >= 0) {
					search_path.push_back(finger);
					finger = p_skeleton->get_bone_parent(finger);
				}
				tips_index = -1;
				for (int j = search_path.size() - 1; j >= 0; j--) {
					if (RegEx("distal").search(p_skeleton->get_bone_name(search_path[j]).to_lower()).is_valid()) {
						tips_index = j - 1;
						break;
					}
				}
				if (tips_index < 0) {
					for (int j = 0; j < search_path.size(); j++) {
						if (RegEx("tip|leaf").search(p_skeleton->get_bone_name(search_path[j]).to_lower()).is_valid()) {
							tips_index = j;
							break;
						}
					}
				}
				if (tips_index < 0) {
					if (i == 0) {
						thumb_tips_size = MAX(0, (int)search_path.size() - 3);
					}
					tips_index = thumb_tips_size - 1;
				}
				for (int j = 0; j <= tips_index && !search_path.is_empty(); j++) {
					search_path.remove_at(0);
				}
				search_path.reverse();
				if (search_path.size() == 1) {
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
					named_found = true;
				} else if (search_path.size() == 2) {
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][1], p_skeleton->get_bone_name(search_path[1]));
					named_found = true;
				} else if (search_path.size() >= 3) {
					search_path = search_path.slice(-3);
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][1], p_skeleton->get_bone_name(search_path[1]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][2], p_skeleton->get_bone_name(search_path[2]));
					named_found = true;
				}
			}
			picklist.clear();
			search_path.clear();
		}

		if (!named_found) {
			picklist.push_back("finger");
			RegEx finger_re("finger");
			search_path = p_skeleton->get_bone_children(p_hand_or_palm);
			Vector<String> finger_names;
			for (int i = 0; i < search_path.size(); i++) {
				String bn = p_skeleton->get_bone_name(search_path[i]);
				if (finger_re.search(bn.to_lower()).is_valid()) {
					finger_names.push_back(bn);
				}
			}
			finger_names.sort();
			search_path.clear();
			for (int i = 0; i < finger_names.size() && i < 5; i++) {
				int finger_root = p_skeleton->find_bone(finger_names[i]);
				int finger = search_bone_by_name(p_skeleton, picklist, p_seg, finger_root, -1, 0);
				if (finger != -1) {
					while (finger != finger_root && finger >= 0) {
						search_path.push_back(finger);
						finger = p_skeleton->get_bone_parent(finger);
					}
				}
				search_path.push_back(finger_root);
				if (i == 0) {
					thumb_tips_size = MAX(0, (int)search_path.size() - 3);
				}
				tips_index = thumb_tips_size - 1;
				for (int j = 0; j <= tips_index && !search_path.is_empty(); j++) {
					search_path.remove_at(0);
				}
				search_path.reverse();
				if (search_path.size() == 1) {
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
				} else if (search_path.size() == 2) {
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][1], p_skeleton->get_bone_name(search_path[1]));
				} else if (search_path.size() >= 3) {
					search_path = search_path.slice(-3);
					p_bone_map->_set_skeleton_bone_name(fmap[i][0], p_skeleton->get_bone_name(search_path[0]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][1], p_skeleton->get_bone_name(search_path[1]));
					p_bone_map->_set_skeleton_bone_name(fmap[i][2], p_skeleton->get_bone_name(search_path[2]));
				}
				search_path.clear();
			}
			picklist.clear();
		}
	};

	map_hand_fingers(left_hand_or_palm, BONE_SEGREGATION_LEFT, "Left");
	map_hand_fingers(right_hand_or_palm, BONE_SEGREGATION_RIGHT, "Right");

	// 5. Shoulders & Arms
	picklist.push_back("shoulder");
	picklist.push_back("clavicle");
	picklist.push_back("collar");
	int left_shoulder = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips);
	if (left_shoulder != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftShoulder", p_skeleton->get_bone_name(left_shoulder));
	}
	int right_shoulder = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips);
	if (right_shoulder != -1) {
		p_bone_map->_set_skeleton_bone_name("RightShoulder", p_skeleton->get_bone_name(right_shoulder));
	}
	picklist.clear();

	// 5-1. LowerArms
	picklist.push_back("(low|fore).*arm");
	picklist.push_back("elbow");
	picklist.push_back("arm");
	int left_lower_arm = (left_shoulder != -1 && left_hand_or_palm != -1) ? search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, left_shoulder, left_hand_or_palm) : -1;
	if (left_lower_arm == -1 && left_hand_or_palm != -1) {
		left_lower_arm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, hips, left_hand_or_palm);
	}
	if (left_lower_arm != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftLowerArm", p_skeleton->get_bone_name(left_lower_arm));
	}
	int right_lower_arm = (right_shoulder != -1 && right_hand_or_palm != -1) ? search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, right_shoulder, right_hand_or_palm) : -1;
	if (right_lower_arm == -1 && right_hand_or_palm != -1) {
		right_lower_arm = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, hips, right_hand_or_palm);
	}
	if (right_lower_arm != -1) {
		p_bone_map->_set_skeleton_bone_name("RightLowerArm", p_skeleton->get_bone_name(right_lower_arm));
	}
	picklist.clear();

	// 5-2. UpperArms
	picklist.push_back("up.*arm");
	picklist.push_back("arm");
	if (left_lower_arm != -1) {
		int p_ref = left_shoulder != -1 ? left_shoulder : hips;
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, p_ref, left_lower_arm);
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("LeftUpperArm", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	if (right_lower_arm != -1) {
		int p_ref = right_shoulder != -1 ? right_shoulder : hips;
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, p_ref, right_lower_arm);
	}
	if (bone_idx != -1) {
		p_bone_map->_set_skeleton_bone_name("RightUpperArm", p_skeleton->get_bone_name(bone_idx));
	}
	bone_idx = -1;
	picklist.clear();

	// 6. Neck
	picklist.push_back("neck");
	picklist.push_back("head");
	picklist.push_back("face");
	int neck = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_NONE, hips);
	picklist.clear();
	if (neck == -1) {
		int ls_idx = left_shoulder != -1 ? left_shoulder : left_hand_or_palm;
		int rs_idx = right_shoulder != -1 ? right_shoulder : right_hand_or_palm;
		if (ls_idx != -1 && rs_idx != -1) {
			bool detect = false;
			while (ls_idx != hips && ls_idx >= 0 && rs_idx != hips && rs_idx >= 0) {
				ls_idx = p_skeleton->get_bone_parent(ls_idx);
				rs_idx = p_skeleton->get_bone_parent(rs_idx);
				if (ls_idx == rs_idx) {
					detect = true;
					break;
				}
			}
			if (detect) {
				Vector<int> children = p_skeleton->get_bone_children(ls_idx);
				children.erase(ls_idx);
				children.erase(rs_idx);
				for (int i = 0; i < children.size(); i++) {
					if (is_match_with_bone_name(p_skeleton->get_bone_name(children[i]), "spine")) {
						neck = children[i];
						break;
					}
				}
			}
		}
	}

	// 7. Head
	picklist.push_back("head");
	picklist.push_back("face");
	int head = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_NONE, neck);
	if (head == -1 && neck != -1) {
		search_path = p_skeleton->get_bone_children(neck);
		if (search_path.size() == 1) {
			head = search_path[0];
		}
	}
	if (head == -1) {
		if (neck != -1) {
			head = neck;
			neck = -1;
			p_bone_map->_set_skeleton_bone_name("Head", p_skeleton->get_bone_name(head));
		}
	} else {
		if (neck != -1) {
			p_bone_map->_set_skeleton_bone_name("Neck", p_skeleton->get_bone_name(neck));
		}
		p_bone_map->_set_skeleton_bone_name("Head", p_skeleton->get_bone_name(head));
	}
	picklist.clear();
	search_path.clear();

	int neck_or_head = neck != -1 ? neck : head;
	if (neck_or_head != -1) {
		picklist.push_back("eye(?!.*(brow|lash|lid))");
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_LEFT, neck_or_head);
		if (bone_idx != -1) {
			p_bone_map->_set_skeleton_bone_name("LeftEye", p_skeleton->get_bone_name(bone_idx));
		}
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_RIGHT, neck_or_head);
		if (bone_idx != -1) {
			p_bone_map->_set_skeleton_bone_name("RightEye", p_skeleton->get_bone_name(bone_idx));
		}
		picklist.clear();

		picklist.push_back("jaw");
		bone_idx = search_bone_by_name(p_skeleton, picklist, BONE_SEGREGATION_NONE, neck_or_head);
		if (bone_idx != -1) {
			p_bone_map->_set_skeleton_bone_name("Jaw", p_skeleton->get_bone_name(bone_idx));
		}
		bone_idx = -1;
		picklist.clear();
	}

	// 8. UpperChest / Chest / Spine
	if (neck_or_head == -1) {
		return;
	}
	int chest_or_upper_chest = p_skeleton->get_bone_parent(neck_or_head);
	bool is_appropriate = true;
	if (left_shoulder != -1) {
		bone_idx = p_skeleton->get_bone_parent(left_shoulder);
		bool detect = false;
		while (bone_idx != hips && bone_idx >= 0) {
			if (bone_idx == chest_or_upper_chest) {
				detect = true;
				break;
			}
			bone_idx = p_skeleton->get_bone_parent(bone_idx);
		}
		if (!detect) {
			is_appropriate = false;
		}
	}
	if (right_shoulder != -1) {
		bone_idx = p_skeleton->get_bone_parent(right_shoulder);
		bool detect = false;
		while (bone_idx != hips && bone_idx >= 0) {
			if (bone_idx == chest_or_upper_chest) {
				detect = true;
				break;
			}
			bone_idx = p_skeleton->get_bone_parent(bone_idx);
		}
		if (!detect) {
			is_appropriate = false;
		}
	}
	if (!is_appropriate) {
		if (left_shoulder != -1 && right_shoulder != -1 && p_skeleton->get_bone_parent(left_shoulder) == p_skeleton->get_bone_parent(right_shoulder)) {
			chest_or_upper_chest = p_skeleton->get_bone_parent(left_shoulder);
		} else {
			chest_or_upper_chest = -1;
		}
	}
	if (chest_or_upper_chest == -1 || chest_or_upper_chest == hips) {
		return;
	}

	// 9. Spines
	bone_idx = p_skeleton->get_bone_parent(chest_or_upper_chest);
	while (bone_idx != hips && bone_idx >= 0) {
		search_path.push_back(bone_idx);
		bone_idx = p_skeleton->get_bone_parent(bone_idx);
	}
	search_path.reverse();
	if (search_path.is_empty()) {
		p_bone_map->_set_skeleton_bone_name("Spine", p_skeleton->get_bone_name(chest_or_upper_chest));
	} else if (search_path.size() == 1) {
		p_bone_map->_set_skeleton_bone_name("Spine", p_skeleton->get_bone_name(search_path[0]));
		p_bone_map->_set_skeleton_bone_name("Chest", p_skeleton->get_bone_name(chest_or_upper_chest));
	} else {
		p_bone_map->_set_skeleton_bone_name("Spine", p_skeleton->get_bone_name(search_path[0]));
		p_bone_map->_set_skeleton_bone_name("Chest", p_skeleton->get_bone_name(search_path[search_path.size() - 1]));
		p_bone_map->_set_skeleton_bone_name("UpperChest", p_skeleton->get_bone_name(chest_or_upper_chest));
	}
}

static Vector<int> resolve_bone_indices(Skeleton3D *p_skeleton, const Dictionary &p_args) {
	Vector<int> indices;
	if (!p_args.has("bones") || p_args["bones"].get_type() != Variant::ARRAY) {
		for (int i = 0; i < p_skeleton->get_bone_count(); i++) {
			indices.push_back(i);
		}
		return indices;
	}
	Array bones_arr = p_args["bones"];
	if (bones_arr.is_empty()) {
		for (int i = 0; i < p_skeleton->get_bone_count(); i++) {
			indices.push_back(i);
		}
		return indices;
	}
	for (int i = 0; i < bones_arr.size(); i++) {
		Variant v = bones_arr[i];
		int idx = -1;
		if (v.get_type() == Variant::INT || v.get_type() == Variant::FLOAT) {
			idx = (int)v;
		} else if (v.get_type() == Variant::STRING || v.get_type() == Variant::STRING_NAME) {
			idx = p_skeleton->find_bone(String(v));
		}
		if (idx >= 0 && idx < p_skeleton->get_bone_count() && !indices.has(idx)) {
			indices.push_back(idx);
		}
	}
	return indices;
}

} // namespace rig_svc_detail

Vector<AuthoringCommandSpec> RigService::get_command_specs() const {
	using namespace AuthoringSchema;
	Vector<AuthoringCommandSpec> specs;

	// 1. rig.create_physical_skeleton
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.create_physical_skeleton";
		s.summary = "Generate a ragdoll PhysicalBoneSimulator3D + PhysicalBone3D + capsule CollisionShape3D hierarchy on a Skeleton3D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["bones"] = array_prop(string_prop(), "Optional bone name filter list (default: all parent bones with children).");
		props["simulator_name"] = string_prop("Optional name for PhysicalBoneSimulator3D node (default 'PhysicalBoneSimulator3D').");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["simulator_path"] = string_prop();
		res["physical_bone_count"] = integer_prop();
		res["physical_bones"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 2. rig.generate_bone_map
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.generate_bone_map";
		s.summary = "Auto-map a Skeleton3D to SkeletonProfileHumanoid or a custom SkeletonProfile and save a BoneMap .tres/.res.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path containing the Skeleton3D.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["output_path"] = string_prop("Output res:// path for saved BoneMap resource (.tres/.res).");
		props["profile_path"] = string_prop("Optional custom SkeletonProfile resource path (default: SkeletonProfileHumanoid).");
		props["overrides"] = object(Dictionary(), Array(), true);
		s.args_schema = object(props, req("scene_path", "node_path", "output_path"));
		Dictionary res;
		res["output_path"] = string_prop();
		res["profile_type"] = string_prop();
		res["mapped_count"] = integer_prop();
		res["total_profile_bones"] = integer_prop();
		res["mappings"] = object();
		res["unmapped_required"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 3. rig.retarget_skeleton
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.retarget_skeleton";
		s.summary = "Retarget a Skeleton3D using a BoneMap (track organizer, bone renamer, and rest fixer).";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path containing the Skeleton3D.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["bone_map_path"] = string_prop("Path to BoneMap .tres/.res resource.");
		props["rename_bones"] = boolean_prop("Rename skeleton/skin/animation bones to profile names (default true).");
		props["fix_rest"] = boolean_prop("Apply PostImportPluginSkeletonRestFixer (default true).");
		props["organize_tracks"] = boolean_prop("Run PostImportPluginSkeletonTrackOrganizer (default true).");
		props["apply_node_transforms"] = boolean_prop("Bake ancestor Node3D transforms into skeleton (default true).");
		props["normalize_position_tracks"] = boolean_prop("Normalize animation position tracks by motion_scale (default true).");
		props["reset_poses"] = boolean_prop("Reset all bone poses after retargeting (default true).");
		props["retarget_method"] = integer_prop("Rest fixer method: 0=None, 1=Overwrite Axis, 2=Use Retarget Modifier (default 1).");
		props["fix_silhouette"] = boolean_prop("Enable silhouette fixing against profile reference pose (default false).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path", "bone_map_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["node_path"] = string_prop();
		res["bone_count"] = integer_prop();
		res["bone_names"] = array_prop(string_prop());
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 4. rig.pose_to_rest
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.pose_to_rest";
		s.summary = "Overwrite rest poses on a Skeleton3D from current bone poses.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["bones"] = array_prop(any_prop(), "Optional array of bone names or indices (default: all bones).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["updated_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 5. rig.reset_pose
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.reset_pose";
		s.summary = "Reset bone poses (and optionally bone skin scales) on a Skeleton3D back to rest pose.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["bones"] = array_prop(any_prop(), "Optional array of bone names or indices (default: all bones).");
		props["reset_skin_scale"] = boolean_prop("Also reset bone skin scales (default false).");
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["reset_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 6. rig.skeleton2d_overwrite_rest
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.skeleton2d_overwrite_rest";
		s.summary = "Overwrite rest poses from current transforms (or reset transforms to rest) for all Bone2D nodes in a Skeleton2D.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to Skeleton2D node.");
		Array mode_enum;
		mode_enum.push_back("overwrite_rest");
		mode_enum.push_back("reset_to_rest");
		props["mode"] = string_prop("Operation mode: 'overwrite_rest' or 'reset_to_rest' (default 'overwrite_rest').", mode_enum);
		props["save_scene"] = boolean_prop("Persist scene after mutation (default true).");
		s.args_schema = object(props, req("scene_path", "node_path"));
		Dictionary res;
		res["scene_path"] = string_prop();
		res["bone_count"] = integer_prop();
		res["mode"] = string_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	// 7. rig.export_skeleton_profile
	{
		AuthoringCommandSpec s;
		s.cmd = "rig.export_skeleton_profile";
		s.summary = "Export a Skeleton3D bone hierarchy and rest poses to a SkeletonProfile .tres/.res resource.";
		Dictionary props;
		props["scene_path"] = string_prop("Scene res:// path.");
		props["node_path"] = string_prop("Path to Skeleton3D node.");
		props["output_path"] = string_prop("Output res:// path for saved SkeletonProfile resource.");
		s.args_schema = object(props, req("scene_path", "node_path", "output_path"));
		Dictionary res;
		res["output_path"] = string_prop();
		res["bone_count"] = integer_prop();
		s.result_schema = object(res);
		s.mutates_project = true;
		specs.push_back(s);
	}

	return specs;
}

AuthoringOpResult RigService::execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) {
	using namespace rig_svc_detail;
	if (p_cmd == "rig.create_physical_skeleton") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String simulator_name = p_args.get("simulator_name", "PhysicalBoneSimulator3D");
		bool save_scene = p_args.get("save_scene", true);

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		const int bone_count = skeleton->get_bone_count();
		if (bone_count == 0) {
			return AuthoringOpResult::failure("EMPTY_SKELETON", node_path, "Cannot create a physical skeleton for a Skeleton3D with no bones.");
		}

		HashSet<String> bone_filter;
		bool use_filter = false;
		if (p_args.has("bones") && p_args["bones"].get_type() == Variant::ARRAY) {
			Array f = p_args["bones"];
			if (!f.is_empty()) {
				use_filter = true;
				for (int i = 0; i < f.size(); i++) {
					bone_filter.insert(String(f[i]));
				}
			}
		}

		Vector<RagdollBoneInfo> bones_infos;
		bones_infos.resize(bone_count);

		PhysicalBoneSimulator3D *simulator = memnew(PhysicalBoneSimulator3D);
		simulator->set_name(simulator_name.is_empty() ? "PhysicalBoneSimulator3D" : simulator_name);
		skeleton->add_child(simulator, true);
		simulator->set_owner(edit.root);

		Array created_bone_names;
		for (int bone_id = 0; bone_id < bone_count; ++bone_id) {
			const int parent = skeleton->get_bone_parent(bone_id);
			if (parent < 0) {
				bones_infos.write[bone_id].relative_rest = skeleton->get_bone_rest(bone_id);
			} else {
				const int parent_parent = skeleton->get_bone_parent(parent);
				bones_infos.write[bone_id].relative_rest = bones_infos[parent].relative_rest * skeleton->get_bone_rest(bone_id);

				String parent_name = skeleton->get_bone_name(parent);
				if (use_filter && !bone_filter.has(parent_name)) {
					continue;
				}

				if (!bones_infos[parent].physical_bone) {
					PhysicalBone3D *physical_bone = create_physical_bone_node(skeleton, parent, bone_id);
					if (physical_bone && physical_bone->get_child_count() > 0) {
						CollisionShape3D *cshape = Object::cast_to<CollisionShape3D>(physical_bone->get_child(0));
						if (cshape) {
							bones_infos.write[parent].physical_bone = physical_bone;
							simulator->add_child(physical_bone, true);
							physical_bone->set_owner(edit.root);
							cshape->set_owner(edit.root);
							physical_bone->set_bone_name(parent_name);
							if (parent_parent != -1) {
								physical_bone->set_joint_type(PhysicalBone3D::JOINT_TYPE_PIN);
							}
							created_bone_names.push_back(parent_name);
						} else {
							memdelete(physical_bone);
						}
					}
				}
			}
		}

		if (save_scene) {
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["simulator_path"] = String(edit.root->get_path_to(simulator));
		out["physical_bone_count"] = created_bone_names.size();
		out["physical_bones"] = created_bone_names;
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.generate_bone_map") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));
		String profile_path = to_res_path_safe(p_ctx, p_args.get("profile_path", ""));

		if (output_path.is_empty()) {
			return AuthoringOpResult::failure("INVALID_ARGS", "output_path", "output_path must be non-empty.");
		}

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		Ref<SkeletonProfile> profile;
		bool is_humanoid = false;
		if (!profile_path.is_empty()) {
			profile = ResourceLoader::load(profile_path, "SkeletonProfile");
			if (profile.is_null()) {
				return AuthoringOpResult::failure("LOAD_FAILED", profile_path, vformat("Failed to load SkeletonProfile from '%s'.", profile_path));
			}
			is_humanoid = Object::cast_to<SkeletonProfileHumanoid>(profile.ptr()) != nullptr;
		} else {
			Ref<SkeletonProfileHumanoid> humanoid;
			humanoid.instantiate();
			profile = humanoid;
			is_humanoid = true;
		}

		Ref<BoneMap> bone_map;
		bone_map.instantiate();
		bone_map->set_profile(profile);

		if (is_humanoid) {
			auto_map_humanoid_bones(skeleton, bone_map);
		}

		// Also match exact / case-insensitive bone names for any unmapped profile bones (covers custom profiles too).
		HashMap<String, String> lower_to_skel;
		for (int i = 0; i < skeleton->get_bone_count(); i++) {
			String bn = skeleton->get_bone_name(i);
			lower_to_skel[bn.to_lower()] = bn;
		}
		for (int i = 0; i < profile->get_bone_size(); i++) {
			StringName pbn = profile->get_bone_name(i);
			if (bone_map->get_skeleton_bone_name(pbn) == StringName()) {
				String lower = String(pbn).to_lower();
				if (lower_to_skel.has(lower)) {
					bone_map->_set_skeleton_bone_name(pbn, lower_to_skel[lower]);
				}
			}
		}

		// Apply explicit user overrides.
		if (p_args.has("overrides") && p_args["overrides"].get_type() == Variant::DICTIONARY) {
			Dictionary ov = p_args["overrides"];
			Array keys = ov.keys();
			for (int i = 0; i < keys.size(); i++) {
				String pbn = String(keys[i]);
				String sbn = String(ov[keys[i]]);
				bone_map->set_skeleton_bone_name(pbn, sbn);
			}
		}

		ensure_parent_dir(p_ctx, output_path);
		record_file_write(p_ctx, output_path);
		Error serr = ResourceSaver::save(bone_map, output_path, ResourceSaver::FLAG_CHANGE_PATH);
		if (serr != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save BoneMap '%s' (err %d).", output_path, (int)serr));
		}

		Dictionary mappings;
		Array unmapped_required;
		int mapped_count = 0;
		for (int i = 0; i < profile->get_bone_size(); i++) {
			StringName pbn = profile->get_bone_name(i);
			StringName sbn = bone_map->get_skeleton_bone_name(pbn);
			if (sbn != StringName()) {
				mappings[String(pbn)] = String(sbn);
				mapped_count++;
			} else if (profile->is_required(i)) {
				unmapped_required.push_back(String(pbn));
			}
		}

		Dictionary out;
		out["output_path"] = output_path;
		out["profile_type"] = profile->get_class();
		out["mapped_count"] = mapped_count;
		out["total_profile_bones"] = profile->get_bone_size();
		out["mappings"] = mappings;
		out["unmapped_required"] = unmapped_required;
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.retarget_skeleton") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String bone_map_path = to_res_path_safe(p_ctx, p_args.get("bone_map_path", ""));
		bool rename_bones = p_args.get("rename_bones", true);
		bool fix_rest = p_args.get("fix_rest", true);
		bool organize_tracks = p_args.get("organize_tracks", true);
		bool apply_node_transforms = p_args.get("apply_node_transforms", true);
		bool normalize_position_tracks = p_args.get("normalize_position_tracks", true);
		bool reset_poses = p_args.get("reset_poses", true);
		int retarget_method = (int)p_args.get("retarget_method", 1);
		bool fix_silhouette = p_args.get("fix_silhouette", false);
		bool save_scene = p_args.get("save_scene", true);

		Ref<BoneMap> bone_map = ResourceLoader::load(bone_map_path, "BoneMap");
		if (bone_map.is_null() || bone_map->get_profile().is_null()) {
			return AuthoringOpResult::failure("LOAD_FAILED", bone_map_path, vformat("Failed to load valid BoneMap with profile from '%s'.", bone_map_path));
		}

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		// Build exact options dictionary expected by upstream PostImportPluginSkeleton* classes.
		Dictionary options;
		options["retarget/bone_map"] = bone_map;
		options["retarget/remove_tracks/except_bone_transform"] = false;
		options["retarget/remove_tracks/unimportant_positions"] = true;
		options["retarget/remove_tracks/unmapped_bones"] = 0;
		options["retarget/bone_renamer/rename_bones"] = rename_bones;
		options["retarget/bone_renamer/unique_node/make_unique"] = false;
		options["retarget/bone_renamer/unique_node/skeleton_name"] = String(skeleton->get_name());
		options["retarget/rest_fixer/apply_node_transforms"] = apply_node_transforms;
		options["retarget/rest_fixer/normalize_position_tracks"] = normalize_position_tracks;
		options["retarget/rest_fixer/reset_all_bone_poses_after_import"] = reset_poses;
		options["retarget/rest_fixer/retarget_method"] = retarget_method;
		options["retarget/rest_fixer/keep_global_rest_on_leftovers"] = true;
		options["retarget/rest_fixer/copy_bone_skin_scale"] = true;
		options["retarget/rest_fixer/use_global_pose"] = true;
		options["retarget/rest_fixer/original_skeleton_name"] = String("OriginalSkeleton");
		options["retarget/rest_fixer/fix_silhouette/enable"] = fix_silhouette;
		options["retarget/rest_fixer/fix_silhouette/filter"] = Array();
		options["retarget/rest_fixer/fix_silhouette/threshold"] = 15.0;
		options["retarget/rest_fixer/fix_silhouette/base_height_adjustment"] = 0.0;

		// Build rename map for live MeshInstance3D Skins (PostImportPluginSkeletonRenamer only inspects ImporterMeshInstance3D).
		HashMap<String, String> skin_rename_map;
		Ref<SkeletonProfile> profile = bone_map->get_profile();
		if (rename_bones && profile.is_valid()) {
			for (int i = 0; i < profile->get_bone_size(); i++) {
				String pbn = profile->get_bone_name(i);
				String sbn = bone_map->get_skeleton_bone_name(pbn);
				if (!sbn.is_empty() && sbn != pbn) {
					skin_rename_map[sbn] = pbn;
				}
			}
		}

		if (organize_tracks) {
			Ref<PostImportPluginSkeletonTrackOrganizer> organizer;
			organizer.instantiate();
			organizer->internal_process(EditorScenePostImportPlugin::INTERNAL_IMPORT_CATEGORY_SKELETON_3D_NODE, edit.root, skeleton, Ref<Resource>(), options);
		}
		if (rename_bones) {
			Ref<PostImportPluginSkeletonRenamer> renamer;
			renamer.instantiate();
			renamer->internal_process(EditorScenePostImportPlugin::INTERNAL_IMPORT_CATEGORY_SKELETON_3D_NODE, edit.root, skeleton, Ref<Resource>(), options);

			// Update MeshInstance3D skins in live .tscn scenes.
			TypedArray<Node> mesh_nodes = edit.root->find_children("*", "MeshInstance3D");
			for (int i = 0; i < mesh_nodes.size(); i++) {
				MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(mesh_nodes[i]);
				if (!mi || mi->get_skin().is_null()) {
					continue;
				}
				Node *sk_node = mi->get_node_or_null(mi->get_skeleton_path());
				if (sk_node == skeleton) {
					Ref<Skin> skin = mi->get_skin();
					for (int b = 0; b < skin->get_bind_count(); b++) {
						String cur_name = skin->get_bind_name(b);
						if (skin_rename_map.has(cur_name)) {
							skin->set_bind_name(b, skin_rename_map[cur_name]);
						}
					}
				}
			}
		}
		if (fix_rest) {
			Ref<PostImportPluginSkeletonRestFixer> rest_fixer;
			rest_fixer.instantiate();
			rest_fixer->internal_process(EditorScenePostImportPlugin::INTERNAL_IMPORT_CATEGORY_SKELETON_3D_NODE, edit.root, skeleton, Ref<Resource>(), options);
		}

		// Ensure any nodes created by rest fixer (e.g., RetargetModifier3D) have valid scene owners.
		set_owner_recursive(edit.root, edit.root);

		if (save_scene) {
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
		}

		Array bone_names;
		for (int i = 0; i < skeleton->get_bone_count(); i++) {
			bone_names.push_back(skeleton->get_bone_name(i));
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(skeleton));
		out["bone_count"] = skeleton->get_bone_count();
		out["bone_names"] = bone_names;
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.pose_to_rest") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		bool save_scene = p_args.get("save_scene", true);

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		Vector<int> indices = resolve_bone_indices(skeleton, p_args);
		for (int idx : indices) {
			skeleton->set_bone_rest(idx, skeleton->get_bone_pose(idx));
		}

		if (save_scene) {
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(skeleton));
		out["updated_count"] = indices.size();
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.reset_pose") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		bool reset_skin_scale = p_args.get("reset_skin_scale", false);
		bool save_scene = p_args.get("save_scene", true);

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		Vector<int> indices = resolve_bone_indices(skeleton, p_args);
		if (indices.size() == skeleton->get_bone_count()) {
			skeleton->reset_bone_poses(reset_skin_scale);
		} else {
			for (int idx : indices) {
				skeleton->reset_bone_pose(idx, reset_skin_scale);
			}
		}

		if (save_scene) {
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(skeleton));
		out["reset_count"] = indices.size();
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.skeleton2d_overwrite_rest") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String mode = p_args.get("mode", "overwrite_rest");
		bool save_scene = p_args.get("save_scene", true);

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}
		edit.attach_to_tree();

		Skeleton2D *skel2d = Object::cast_to<Skeleton2D>(edit.find_node(node_path));
		if (!skel2d) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton2D not found at '%s'.", node_path));
		}

		int count = skel2d->get_bone_count();
		if (count == 0) {
			return AuthoringOpResult::failure("EMPTY_SKELETON", node_path, "Skeleton2D has no child Bone2D nodes.");
		}

		for (int i = 0; i < count; i++) {
			Bone2D *bone = skel2d->get_bone(i);
			if (!bone) {
				continue;
			}
			if (mode == "reset_to_rest") {
				bone->set_transform(bone->get_rest());
			} else {
				bone->set_rest(bone->get_transform());
			}
		}

		if (save_scene) {
			Error serr = edit.save();
			if (serr != OK) {
				return AuthoringOpResult::failure("SAVE_FAILED", edit.res_path, vformat("Failed to save scene '%s' (err %d).", edit.res_path, (int)serr));
			}
		}

		Dictionary out;
		out["scene_path"] = edit.res_path;
		out["node_path"] = String(edit.root->get_path_to(skel2d));
		out["bone_count"] = count;
		out["mode"] = mode;
		return AuthoringOpResult::success(out);
	}

	if (p_cmd == "rig.export_skeleton_profile") {
		String scene_path = p_args.get("scene_path", "");
		String node_path = p_args.get("node_path", "");
		String output_path = to_res_path_safe(p_ctx, p_args.get("output_path", ""));

		ScopedRigScene edit(p_ctx);
		AuthoringOpResult err_res;
		if (!edit.load(scene_path, err_res)) {
			return err_res;
		}

		Skeleton3D *skeleton = Object::cast_to<Skeleton3D>(edit.find_node(node_path));
		if (!skeleton) {
			return AuthoringOpResult::failure("NODE_NOT_FOUND", node_path, vformat("Skeleton3D not found at '%s'.", node_path));
		}

		const int bone_count = skeleton->get_bone_count();
		if (bone_count == 0) {
			return AuthoringOpResult::failure("EMPTY_SKELETON", node_path, "Cannot export a SkeletonProfile for a Skeleton3D with no bones.");
		}

		Ref<SkeletonProfile> sp;
		sp.instantiate();
		sp->set_group_size(1);
		sp->set_bone_size(bone_count);

		Vector<Vector2> handle_positions;
		Vector2 position_max;
		Vector2 position_min;

		for (int i = 0; i < bone_count; i++) {
			sp->set_bone_name(i, skeleton->get_bone_name(i));
			int parent = skeleton->get_bone_parent(i);
			if (parent >= 0) {
				sp->set_bone_parent(i, skeleton->get_bone_name(parent));
			}
			sp->set_reference_pose(i, skeleton->get_bone_rest(i));

			Transform3D grest = skeleton->get_bone_global_rest(i);
			Vector2 xy(grest.origin.x, grest.origin.y);
			handle_positions.push_back(xy);
			if (i == 0) {
				position_max = xy;
				position_min = xy;
			} else {
				position_max = position_max.max(xy);
				position_min = position_min.min(xy);
			}
		}

		Vector2 bound = position_max - position_min;
		Vector2 center = (position_max + position_min) * 0.5f;
		float nrm = MAX(bound.x, bound.y);
		if (nrm > 0.0f) {
			for (int i = 0; i < bone_count; i++) {
				Vector2 p = (handle_positions[i] - center) / nrm * 0.9f;
				sp->set_handle_offset(i, Vector2(0.5f + p.x, 0.5f - p.y));
			}
		}

		ensure_parent_dir(p_ctx, output_path);
		record_file_write(p_ctx, output_path);
		Error serr = ResourceSaver::save(sp, output_path, ResourceSaver::FLAG_CHANGE_PATH);
		if (serr != OK) {
			return AuthoringOpResult::failure("SAVE_FAILED", output_path, vformat("Failed to save SkeletonProfile '%s' (err %d).", output_path, (int)serr));
		}

		Dictionary out;
		out["output_path"] = output_path;
		out["bone_count"] = bone_count;
		return AuthoringOpResult::success(out);
	}

	return AuthoringOpResult::failure("UNKNOWN_COMMAND", p_cmd, vformat("RigService does not handle command '%s'.", p_cmd));
}

void register_rig_service() {
	AuthoringServiceRegistry::register_service(memnew(RigService));
}
