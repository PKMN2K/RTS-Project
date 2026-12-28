extends SceneTree
## Exercise migration, references, numeric bounds, the portable object format and the live host.
const Map=preload("res://map_data.gd")
const Obj=Map.Obj
var errors=0
var path="user://armory-%d"%OS.get_process_id()
func _initialize(): run.call_deferred()
func check(ok,msg):
    if not ok:
        errors+=1
        push_error(msg)

func run():
    var d=Map.create(false)
    if not d.has("book"):
        push_error("Missing map armory")
        quit(1)
        return
    d.types[1].weapon=2
    d.types[1].slots=[7,8,9]
    d.types[1].producer=5
    d.types[5].slots=[5,0,0]
    d.book[2].damage=73
    d.book[7].name="Echo screen"
    check(not Map.save_map(path,d),"Save equipped unit")
    var other=Map.read_map(path)
    check(other.get("data")==d,"Reopen with stable ability IDs")
    var package=Obj.collect(d.types,1,d.book)
    check(package.book.size()==5,"Only referenced records travel with a unit and its factory")
    Map.save_document(path,Obj.encode_type(package))
    var shared=Obj.load_type(path)
    check(shared.has("types"),"Parse shared equipment")
    var fresh=Map.create()
    var result=Obj.merge(fresh.types,shared,fresh.book)
    var p=result.types[result.id]
    check(result.book[p.weapon].damage==73 and fresh.book[2].damage!=73,"Remap colliding weapon ID")
    check(result.book[p.slots[0]].name=="Echo screen" and result.types[p.producer].slots[0]==5,"Preserve abilities on both objects")
    for key in ["damage","effect","id","name","targets"]:
        var raw=JSON.parse_string(Map.encode(d))
        raw.armory[0][key]={"name":"", "effect":22, "id":0, "damage":1.5, "targets":0}[key]
        Map.save_document(path,JSON.stringify(raw))
        check(Map.read_map(path).has("error"),"Reject invalid armory "+key)
    for bad in [[99,0,0],[7,7,0],[1,0,0],[7,8],[-1,0,0]]:
        d.types[1].slots=bad
        check(Map.issue(d)!="","Reject missing, duplicate, wrong-category or invalid slots")
    d.types[1].slots=[7,0,0]
    d.types[1].energy=1
    check(Map.issue(d)!="","Alert when energy is insufficient")
    d.types[1].energy=100
    check(Map.launch(d).units[2][12]==100,"Export energy")
    var snap=JSON.parse_string(BreakwaterSim.dispatch(17,1<<3,0,0,0))
    check(snap.result==0 and snap.units[2][13]==d.book[7].power,"Launch a self shield from the saved library")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    if not errors: print("BREAKWATER PASS: map armory, object transfer, references, bounds and live casts")
    quit(int(errors>0))
