# Daemon Commands: `rig.*`

Namespace `rig` exposes **7** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `rig.create_physical_skeleton` `[mutates_project]`

Generate a ragdoll PhysicalBoneSimulator3D + PhysicalBone3D + capsule CollisionShape3D hierarchy on a Skeleton3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `bones` | `array<string>` | no | Optional bone name filter list (default: all parent bones with children). |
| `simulator_name` | `string` | no | Optional name for PhysicalBoneSimulator3D node (default 'PhysicalBoneSimulator3D'). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `simulator_path`: `string`, `physical_bone_count`: `integer`, `physical_bones`: `array<string>`

```json
{"cmd":"rig.create_physical_skeleton","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `rig.generate_bone_map` `[mutates_project]`

Auto-map a Skeleton3D to SkeletonProfileHumanoid or a custom SkeletonProfile and save a BoneMap .tres/.res.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path containing the Skeleton3D. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `output_path` | `string` | yes | Output res:// path for saved BoneMap resource (.tres/.res). |
| `profile_path` | `string` | no | Optional custom SkeletonProfile resource path (default: SkeletonProfileHumanoid). |
| `overrides` | `object` | no |  |

**Returns:** `output_path`: `string`, `profile_type`: `string`, `mapped_count`: `integer`, `total_profile_bones`: `integer`, `mappings`: `object`, `unmapped_required`: `array<string>`

```json
{"cmd":"rig.generate_bone_map","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName","output_path":"res://assets/output.tres"}}
```

## `rig.retarget_skeleton` `[mutates_project]`

Retarget a Skeleton3D using a BoneMap (track organizer, bone renamer, and rest fixer).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path containing the Skeleton3D. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `bone_map_path` | `string` | yes | Path to BoneMap .tres/.res resource. |
| `rename_bones` | `boolean` | no | Rename skeleton/skin/animation bones to profile names (default true). |
| `fix_rest` | `boolean` | no | Apply PostImportPluginSkeletonRestFixer (default true). |
| `organize_tracks` | `boolean` | no | Run PostImportPluginSkeletonTrackOrganizer (default true). |
| `apply_node_transforms` | `boolean` | no | Bake ancestor Node3D transforms into skeleton (default true). |
| `normalize_position_tracks` | `boolean` | no | Normalize animation position tracks by motion_scale (default true). |
| `reset_poses` | `boolean` | no | Reset all bone poses after retargeting (default true). |
| `retarget_method` | `integer` | no | Rest fixer method: 0=None, 1=Overwrite Axis, 2=Use Retarget Modifier (default 1). |
| `fix_silhouette` | `boolean` | no | Enable silhouette fixing against profile reference pose (default false). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `bone_count`: `integer`, `bone_names`: `array<string>`

```json
{"cmd":"rig.retarget_skeleton","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName","bone_map_path":"value"}}
```

## `rig.pose_to_rest` `[mutates_project]`

Overwrite rest poses on a Skeleton3D from current bone poses.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `bones` | `array` | no | Optional array of bone names or indices (default: all bones). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `updated_count`: `integer`

```json
{"cmd":"rig.pose_to_rest","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `rig.reset_pose` `[mutates_project]`

Reset bone poses (and optionally bone skin scales) on a Skeleton3D back to rest pose.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `bones` | `array` | no | Optional array of bone names or indices (default: all bones). |
| `reset_skin_scale` | `boolean` | no | Also reset bone skin scales (default false). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `reset_count`: `integer`

```json
{"cmd":"rig.reset_pose","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `rig.skeleton2d_overwrite_rest` `[mutates_project]`

Overwrite rest poses from current transforms (or reset transforms to rest) for all Bone2D nodes in a Skeleton2D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to Skeleton2D node. |
| `mode` | `string (overwrite_rest|reset_to_rest)` | no | Operation mode: 'overwrite_rest' or 'reset_to_rest' (default 'overwrite_rest'). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `bone_count`: `integer`, `mode`: `string`

```json
{"cmd":"rig.skeleton2d_overwrite_rest","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `rig.export_skeleton_profile` `[mutates_project]`

Export a Skeleton3D bone hierarchy and rest poses to a SkeletonProfile .tres/.res resource.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to Skeleton3D node. |
| `output_path` | `string` | yes | Output res:// path for saved SkeletonProfile resource. |

**Returns:** `output_path`: `string`, `bone_count`: `integer`

```json
{"cmd":"rig.export_skeleton_profile","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName","output_path":"res://assets/output.tres"}}
```

