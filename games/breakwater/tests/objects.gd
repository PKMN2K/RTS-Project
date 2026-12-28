extends SceneTree
const Map=preload("res://map_data.gd")
const Model=preload("res://m3.gd")
var errors=0
var game
func _initialize(): run.call_deferred()
func check(ok,msg):
    if not ok:
        errors+=1
        push_error(msg)
func run():
    var d=Map.create(false)
    check(d.has("types"),"Editable object library missing")
    if errors:
        quit(1)
        return
    var stock=Map.read_map(ProjectSettings.globalize_path("res://../examples/Twin-Inlet.bwmap"))
    check(stock.has("data") and stock.data.types==d.types,"Upgrade a version 1 map")
    var demo=Map.read_map(ProjectSettings.globalize_path("res://../examples/Sunwing.bwmap"))
    check(demo.has("data") and not Map.issue(demo.data),"Example map plays")
    var example=Map.launch(demo.data)
    check(example.income==7 and example.units.size()==14,"Starter map has both armies and functioning production")
    var folder=ProjectSettings.globalize_path("res://").path_join("../models").simplify_path()
    var vessel=Model.new()
    check(vessel.read_file(folder.path_join("Kestrel.m3"),true),"Collect M3 and referenced DDS files")
    var custom=d.types[1].duplicate()
    custom.name="Argent"
    custom.height=365
    custom.hp=389
    custom.model=vessel
    custom.producer=5
    d.types[6]=custom
    d.units.append([5,1,7,16])
    d.units.append([6,1,14,5])
    d.tiles[5][14]=0
    check(Map.issue(d).is_empty(),"Custom aircraft can start over water")
    var path="user://objects-%d.bwmap"%OS.get_process_id()
    check(Map.save_map(path,d)=="","Save map with model")
    var saved=FileAccess.get_file_as_string(path)
    check(not saved.contains(folder) and not saved.contains("user://"),"No local paths in portable maps")
    var loaded=Map.read_map(path)
    check(loaded.has("data"),str(loaded.get("error","")))
    if errors:
        quit(1)
        return
    var copy=loaded.data
    var model=copy.types[6].model
    check(model.images.size()==4 and model.triangles==904 and model.clips.has_animation("Attack"),"Embedded model, textures and animation")
    check(Map.encode(copy)==saved,"Stable map round trip")
    for key in ["hp","base","model","producer","name","height"]:
        var bad=JSON.parse_string(saved)
        bad.objects.back()[key]={"hp":-1,"base":4,"model":99,"producer":1,"name":"   ","height":25}[key]
        var f=FileAccess.open(path,FileAccess.WRITE)
        f.store_string(JSON.stringify(bad))
        f.close()
        check(Map.read_map(path).has("error"),"Reject broken object field "+key)
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    var s=Map.launch(copy)
    check(s and s.units.back()[8]==389 and s.units.back()[11]==365,"Native object definition applied")
    if not errors: print("BREAKWATER PASS: object definitions and M3 packaging")
    quit(1 if errors else 0)
