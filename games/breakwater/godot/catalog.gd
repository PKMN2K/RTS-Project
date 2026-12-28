extends RefCounted
const Model=preload("res://m3.gd")
const NAMES=["Core","Skiff","Breaker","Kestrel"]
const SAMPLE="Kestrel.m3"
const PROFILE="user://breakwater-models.json"
var defaults=[]
var active=[]
var profile={}
var folder=""
var error=""
var warnings=[]
var save_path=PROFILE

func start():
    folder=ProjectSettings.globalize_path("res://").path_join("../models").simplify_path() if OS.has_feature("editor") else OS.get_executable_path().get_base_dir().path_join("models")
    for name in NAMES:
        var model=Model.new()
        if not model.read_file(folder.path_join(name+".m3")):
            error="Cannot load "+name+".m3 · "+model.error
            return false
        defaults.append(model)
        active.append(model)
    if FileAccess.file_exists(save_path) and not "--smoke" in OS.get_cmdline_user_args():
        var stored=JSON.parse_string(FileAccess.get_file_as_string(save_path))
        if not stored is Dictionary:
            warnings.append("Could not read model choices")
            return true
        for id in NAMES.size():
            var choice=stored.get(NAMES[id])
            if not choice is Dictionary: continue
            var path=choice.get("path","")
            var factor=choice.get("scale",1.)
            var turns=choice.get("turns",0)
            if not path is String or typeof(factor) not in [TYPE_FLOAT,TYPE_INT] or typeof(turns) not in [TYPE_INT,TYPE_FLOAT]: continue
            var model=defaults[id]
            if path==SAMPLE:
                model=defaults[3]
            elif path:
                model=Model.new()
                if not model.read_file(path):
                    warnings.append(NAMES[id]+" restored · "+model.error)
                    continue
            set_choice(id,model,clampf(factor,.25,3.),int(turns)%4)
    return true

func set_choice(id,model,factor,turns):
    active[id]=model
    var path=model.path
    if path==defaults[id].path: path=""
    elif path==folder.path_join(SAMPLE): path=SAMPLE
    profile[NAMES[id]]={"path":path,"scale":factor,"turns":turns}

func save():
    var file=FileAccess.open(save_path,FileAccess.WRITE)
    if not file: return false
    file.store_string(JSON.stringify(profile,"  "))
    file.flush()
    return file.get_error()==OK

# Local overrides apply only where the mapper left the model on "Model Bay".
func slot(p): return 0 if p.base==5 else p.base

func appearance(p):
    if typeof(p.model)==TYPE_OBJECT: return p.model
    return active[slot(p)] if p.model<0 else defaults[p.model]

func adjustment(p):
    var local=profile.get(NAMES[slot(p)],{}) if typeof(p.model)==TYPE_INT and p.model<0 else {}
    var scale=p.scale*.01*local.get("scale",1.)
    if p.base in [0,5] and p.footprint==1: scale*=.56
    return [scale,(p.turns+int(local.get("turns",0)))%4]

func fit(actor,id,p={}):
    var source=slot(p) if p else id
    var settings=profile.get(NAMES[source],{})
    var adj=adjustment(p) if p else [settings.get("scale",1.),settings.get("turns",0)]
    var base=defaults[source].mesh.get_aabb()
    var box=actor.definition.mesh.get_aabb()
    var ratio=base.size[base.size.max_axis_index()]/box.size[box.size.max_axis_index()]
    var size=ratio*adj[0]
    actor.scale=Vector3.ONE*size
    actor.rotation.y=adj[1]*PI*.5
    if actor.definition!=defaults[source]:
        var pivot=box.get_center()
        pivot.y=box.position.y
        actor.position=-pivot.rotated(Vector3.UP,actor.rotation.y)*size
        actor.position.y+=.22 if actor.definition.path.get_file()==SAMPLE else .06
