extends Node3D
## Per-instance pose with shared meshes, material variants, clips and textures.
var rig=Skeleton3D.new()
var body=MeshInstance3D.new()
var player=AnimationPlayer.new()
var definition
var current=""
var aliases={}

func configure(asset,materials):
    definition=asset
    rig.name="Rig"
    add_child(rig)
    for joint in asset.joints:
        var idx=rig.get_bone_count()
        rig.add_bone(joint[0])
        rig.set_bone_parent(idx,joint[1])
        var rest=asset.skin.get_bind_pose(idx).affine_inverse()
        if joint[1]>=0: rest=asset.skin.get_bind_pose(joint[1])*rest
        rig.set_bone_rest(idx,rest)
    body.mesh=asset.mesh
    if asset.joints:
        body.skin=asset.skin
        body.skeleton=NodePath("../Rig")
    add_child(body)
    for i in materials.size(): body.set_surface_override_material(i,materials[i])
    player.callback_mode_process=AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
    add_child(player)
    player.add_animation_library("",asset.clips)
    reset_pose()

func reset_pose():
    for i in definition.joints.size():
        var row=definition.joints[i]
        rig.set_bone_pose_position(i,row[2])
        rig.set_bone_pose_rotation(i,row[3])
        rig.set_bone_pose_scale(i,row[4])

func resolve(wanted):
    if not aliases.has(wanted): aliases[wanted]=find_clip(wanted)
    return aliases[wanted]

func find_clip(wanted):
    var list=definition.clips.get_animation_list()
    if wanted in list: return wanted
    for name in list:
        if name.to_lower().begins_with(wanted.to_lower()): return name
    if wanted!="Stand": return resolve("Stand")
    return "" if list.is_empty() else list[0]

# Resolve an action once. A mapped clip can itself have a role name without being redirected.
func action_clip(role):
    if definition.routes.has(role): return definition.routes[role]
    if role in ["Stand","Walk"]: return resolve(role)
    var prefix="Spell" if role in ["Z","X","C"] else role
    var choice=resolve(prefix)
    if choice.to_lower().begins_with(prefix.to_lower()): return choice
    return action_clip("Attack") if role=="Attack Walk" else ""

func play(label,restart=false):
    var choice=resolve(label)
    if choice==current and not restart: return
    player.stop()
    reset_pose()
    current=choice
    if current:
        player.play(current)
        player.advance(0)

func advance(dt):
    if current: player.advance(dt)
