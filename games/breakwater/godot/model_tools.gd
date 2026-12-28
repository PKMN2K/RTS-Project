extends RefCounted
## Build new, verified assets before binding anything. The roster, undo stack and active game may share references.
const Map=preload("res://map_data.gd")
const Obj=Map.Obj
const Model=Obj.Model
const FORMAT="Breakwater model"
const MAPS={"diffuse":"Diffuse","normal_map":"Normal","specular_map":"Specular","emissive":"Emissive"}

static func owners(types,catalog,id):
    var chosen=catalog.appearance(types[id])
    var ids=[]
    for k in Obj.keys(types):
        if catalog.appearance(types[k])==chosen: ids.append(k)
    return ids

static func usage(types):
    var sum=0
    var counted={}
    for p in types.values():
        if typeof(p.model)!=TYPE_OBJECT or counted.has(p.model): continue
        counted[p.model]=true
        sum+=p.model.pack_bytes
    return sum

static func channels(model,key):
    var roles=[]
    for param in MAPS:
        for i in model.mesh.get_surface_count():
            if model.mesh.surface_get_material(i).get_shader_parameter(param)==model.images[key]:
                roles.append(MAPS[param])
                break
    return roles

static func layers(model):
    var keys=model.images.keys()
    keys.sort()
    var out=[]
    for label in MAPS.values():
        for key in keys:
            if not key in out and label in channels(model,key): out.append(key)
    return out

static func load_file(path):
    var ext=path.get_extension().to_lower()
    if ext=="m3":
        var model=Model.new()
        if not model.read_file(path,true): return {"error":model.error}
        if not Obj.clean(model.path,255): return {"error":"Choose a shorter M3 filename."}
        return {"model":model}
    if ext!="bwmodel": return {"error":"Choose an M3 or .bwmodel file."}
    var f=FileAccess.open(path,FileAccess.READ)
    if not f or f.get_length()>Obj.MAP_LIMIT: return {"error":"Missing or oversized model file."}
    var json=JSON.new()
    if json.parse(f.get_as_text())!=OK: return {"error":"Invalid model file."}
    var raw=json.data
    if not raw is Dictionary or raw.get("format")!=FORMAT or not Obj.integer(raw.get("version"),1,1):
        return {"error":"Choose a version 1 Breakwater model."}
    return Obj.decode_asset(raw.get("asset"))

static func bake(model):
    if model.pack: return {"model":model}
    return load_file(model.path)

static func variant(model,routes,paint,files={}):
    var result=Model.new()
    if not result.read_bundle(model.path.get_file(),files if files else model.pack,{"routes":routes,"paint":paint}):
        return {"error":result.error}
    return {"model":result}

static func replace(model,key,bytes):
    if not model.images.has(key) or not model.pack.has(key): return {"error":"Choose a texture layer."}
    var files=model.pack.duplicate()
    files[key]=bytes
    return variant(model,model.routes,model.paint,files)

static func save(path,model):
    var packed=bake(model)
    if packed.has("error"): return packed.error
    var body={"format":FORMAT,"version":1,"asset":Obj.encode_asset(packed.model)}
    return Map.save_document(path,JSON.stringify(body,"\t"))

# Write only flat, verified source basenames. A ZIP contains raw art, not the editor's rendering choices.
static func sources(path,model):
    var packed=bake(model)
    if packed.has("error"): return packed.error
    var asset=packed.model
    for name in [asset.path]+asset.images.keys():
        if not name.is_valid_filename() or name!=name.get_file() or not Obj.clean(name,255):
            return "Choose a model with portable file names."
    var full=ProjectSettings.globalize_path(path)
    var tmp=full+".%s.tmp"%OS.get_process_id()
    var archive=ZIPPacker.new()
    if archive.open(tmp)!=OK: return "Cannot create a ZIP here."
    var ok=true
    for key in asset.pack:
        if archive.start_file(asset.path if key=="mesh" else key)!=OK:
            ok=false
            break
        var stored=archive.write_file(asset.pack[key])
        if archive.close_file()!=OK or stored!=OK:
            ok=false
            break
    if archive.close()!=OK or not ok or DirAccess.rename_absolute(tmp,full)!=OK:
        DirAccess.remove_absolute(tmp)
        return "ZIP export failed. Check disk space and folder permissions."
    return ""
