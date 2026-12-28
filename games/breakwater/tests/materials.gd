extends SceneTree
## Round-trip real material data. A replacement must not mutate a shared model or an old undo step.
const Map=preload("res://map_data.gd")
const Obj=Map.Obj
var errors=0

func check(ok,msg):
    if not ok:
        push_error(msg)
        errors+=1

func _initialize(): run.call_deferred()
func run():
    var catalog=preload("res://catalog.gd").new()
    catalog.save_path="user://unused-%d.json"%OS.get_process_id()
    check(catalog.start(),"Load stock models")
    var assets=load("res://model_tools.gd")
    if not assets:
        push_error("No portable model and texture tools")
        quit(1)
        return
    var folder=catalog.folder
    var d=Map.create()
    d.types[6]=d.types[3].duplicate(true)
    d.types[6].name="Lark"
    var source=catalog.appearance(d.types[3])
    var key="kestrel_diffuse.dds"
    var old=FileAccess.get_file_as_bytes(folder.path_join("Kestrel_Diffuse.dds"))
    var other=FileAccess.get_file_as_bytes(folder.path_join("Breaker_Diffuse.dds"))
    check(assets.owners(d.types,catalog,3)==[3,6],"Shared stock model")
    check(assets.channels(source,key).has("Diffuse"),"Role from shader binding")
    check(assets.channels(source,"kestrel_normal.dds").has("Normal"),"Packed normal")
    var ship=assets.bake(source)
    check(ship.has("model") and ship.model.pack[key]==old,"Pin a stock model")
    var reject=assets.replace(ship.model,key,other.slice(0,132))
    check(reject.has("error") and ship.model.pack[key]==old,"Reject a truncated material")
    check(assets.replace(ship.model,"mesh",other).has("error"),"Never replace geometry through DDS")
    var changed=assets.replace(ship.model,key,other)
    check(changed.has("model") and changed.model.pack[key]==other,"Bind DDS bytes by original reference")
    check(changed.model.images[key]!=ship.model.images[key] and ship.model.pack[key]==old,"Fresh palette and unchanged source")
    var routes={"Walk":"Stand","Attack":"Walk","Attack Walk":"Stand","X":"Attack"}
    var result=assets.variant(changed.model,routes,2)
    check(result.has("model"),"Saved custom bindings")
    check(assets.variant(ship.model,{"Stand":"Missing"},2).has("error"),"Missing clip rejected")
    check(assets.variant(ship.model,{"Wrong":"Stand"},2).has("error"),"Unknown action rejected")
    check(assets.variant(ship.model,{},-1).has("error"),"Invalid finish rejected")
    if errors: quit(1); return
    var model=result.model
    d.types[3].model=model
    d.types[6].model=model
    var root_path="user://material-test-%d"%OS.get_process_id()
    var raw=JSON.parse_string(Map.encode(d))
    check(raw.assets.size()==1 and assets.usage(d.types)==model.pack_bytes,"Count one shared model once")
    var damaged=raw.duplicate(true)
    damaged.assets[0].setup.routes.X=12
    check(Obj.read(damaged).has("error"),"Reject malformed setup in maps")
    var path=root_path+".bwmap"
    check(not Map.save_map(path,d),"Save map")
    var restored=Map.read_map(path).data
    check(restored.types[6].model==restored.types[3].model,"Shared after load")
    check(restored.types[6].model.routes==routes and restored.types[3].model.paint==2,"Preserve clip names and finish")
    check(restored.types[6].model.pack[key]==other and Map.encode(restored)==Map.encode(d),"Lossless file round trip")
    var portable_type=JSON.parse_string(Obj.encode_type(Obj.collect(d.types,3,d.book)))
    check(Obj.read(portable_type,true).types[6].model.routes==routes,"Portable type carries appearance")
    var actor=restored.types[3].model.instantiate(1)
    root.add_child(actor)
    check(actor.action_clip("Attack")=="Walk" and actor.action_clip("Attack Walk")=="Stand","Stationary and moving attack")
    check(actor.action_clip("X")=="Attack" and actor.action_clip("C")=="","Spells use distinct slots")
    check(actor.action_clip("Walk")=="Stand","No alias chaining")
    actor.play("Walk")
    check(actor.current=="Walk","Preview keeps original authored names")
    actor.queue_free()
    var unit=preload("res://armor.gd").new()
    root.add_child(unit)
    var row=[3,1,1,3,0,0,0,100,100,1,8,345,100,0,0,0,0,0,0,0]
    unit.set_up(row,catalog,restored.types[3])
    unit.receive(row)
    check(unit.actor.current=="Stand","Moving attack uses its own binding")
    row[9]=0
    unit.receive(row)
    check(unit.actor.current=="Walk","Stationary attack uses its own binding")
    unit.queue_free()
    var single=assets.variant(ship.model,{"Stand":"Attack"},0).model
    var idler=preload("res://armor.gd").new()
    root.add_child(idler)
    var settings=d.types[3].duplicate()
    settings.model=single
    idler.set_up(row,catalog,settings)
    idler.animate(1.,1.,true)
    idler.animate(.04,1.,true)
    check(idler.actor.player.is_playing(),"Repeat a non-looping clip used for idle")
    idler.queue_free()
    var zip=root_path+".zip"
    check(not assets.sources(zip,model),"Export source ZIP")
    var reader=ZIPReader.new()
    check(reader.open(zip)==OK and reader.get_files().size()==5,"One M3 and its referenced textures")
    check(reader.read_file(key)==other and reader.read_file("Kestrel.m3")==model.pack.mesh,"ZIP contains exact sources")
    reader.close()
    var portable=root_path+".bwmodel"
    check(not assets.save(portable,model),"Write appearance")
    var opened=assets.load_file(portable)
    check(opened.model.pack[key]==other and opened.model.routes==routes and opened.model.paint==2,"Read portable model")
    check(assets.load_file(path).has("error"),"Reject a map as a model")
    for item in [path,portable,zip]: DirAccess.remove_absolute(ProjectSettings.globalize_path(item))
    if not errors: print("BREAKWATER PASS: material replacement, clip assignments, model sharing, ZIP and portable files")
    quit(1 if errors else 0)
