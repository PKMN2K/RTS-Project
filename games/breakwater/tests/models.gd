extends SceneTree
const Model=preload("res://m3.gd")
const TextureReader=preload("res://dds.gd")
var failed=0

func check(ok,reason):
    if not ok:
        push_error(reason)
        failed+=1

func _initialize():
    run.call_deferred()

func run():
    var base=ProjectSettings.globalize_path("res://").path_join("../models").simplify_path()
    var expected={"Core":1824,"Skiff":546,"Breaker":864,"Kestrel":904}
    for name in expected:
        var model=Model.new()
        var path=base.path_join(name+".m3")
        check(model.read_file(path),name+" could not be loaded: "+model.error)
        if model.error: continue
        check(model.triangles==expected[name],"Wrong face count for "+name)
        check(model.joints.size()==2 and model.images.size()==4,"Missing bones or maps for "+name)
        check(model.clips.has_animation("Stand") and model.clips.has_animation("Attack"),"Missing clips")
        check(model.clips.get_animation("Stand").loop_mode==Animation.LOOP_LINEAR,"Looping Stand")
        check(model.clips.get_animation("Attack").loop_mode==Animation.LOOP_NONE,"One-shot Attack")
        var actor=model.instantiate(1)
        root.add_child(actor)
        actor.play("Attack")
        actor.advance(.076)
        check(actor.rig.get_bone_pose_position(1).x<-.15,"Firing sequence did not move bone")
        actor.queue_free()
    var bytes=FileAccess.get_file_as_bytes(base.path_join("Skiff.m3"))
    var dds=FileAccess.get_file_as_bytes(base.path_join("Skiff_Diffuse.dds"))
    check(TextureReader.new().decode(dds.slice(0,129))==null,"Truncated DDS accepted")
    check(not Model.new().parse(bytes.slice(0,42),base),"Truncated model accepted")
    for codec in ["DXT3","ATI2","BC5U"]:
        var alt=dds.duplicate()
        for j in 4: alt[84+j]=codec.unicode_at(j)
        check(TextureReader.new().decode(alt)!=null,"Did not accept "+codec)
    var pixel=dds.slice(0,132)
    for p in [12,16]: pixel.encode_u32(p,1)
    pixel.encode_u32(80,65)
    pixel.encode_u32(84,0)
    pixel.encode_u32(88,32)
    pixel.encode_u32(92,0xff0000)
    pixel.encode_u32(96,0xff00)
    pixel.encode_u32(100,255)
    pixel.encode_u32(104,0xff000000)
    pixel.encode_u32(128,0xffff0000)
    check(TextureReader.new().decode(pixel).get_pixel(0,0)==Color.RED,"BGRA swizzle")
    var broken=bytes.duplicate()
    broken.encode_u32(16,0xffffffff)
    check(not Model.new().parse(broken,base),"Bad model reference accepted")
    var model_offset=bytes.decode_u32(bytes.decode_u32(4)+20)
    var f=bytes.duplicate()
    f.encode_u32(model_offset+100,0x7fffffff)
    check(not Model.new().parse(f,base),"Oversized vertex array accepted")
    check(not Model.new().parse(bytes,"user://missing/"),"Missing textures accepted")
    if not failed: print("BREAKWATER PASS: four MD34 models, DDS materials, skeleton clips and bad inputs")
    quit(1 if failed else 0)
