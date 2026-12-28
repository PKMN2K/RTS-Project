extends RefCounted
## Numeric IDs survive renames and deletions. Only the display layer handles names and models.
const Model=preload("res://m3.gd")
const DEFINE=13
const PROPERTY=14
const LIBRARY=15
const RELAY=4
const OUTPOST=5
const FIRST=6
const TARGETS=["Unarmed","Ground only","Air only","Ground + air"]
const MAP_LIMIT=46*1024*1024
const NAME_LIMIT=32
static var fields=[]
static var templates={}
static var radii=[]
static var limit=0

static func defaults():
    if not templates:
        var db=JSON.parse_string(BreakwaterSim.dispatch(LIBRARY,0,0,0,0))
        limit=int(db.limit)
        fields=db.fields
        for a in db.templates:
            var k=int(a[0])
            radii.append(int(a[2]))
            if k==RELAY: continue
            var p={"base":k,"name":a[1],"model":-1 if k!=OUTPOST else 0,"scale":100,"turns":0}
            for i in fields.size(): p[fields[i][0]]=int(a[i+3])
            templates[k]=p
    return templates.duplicate(true)

static func building(p): return p.base==0 or p.base==OUTPOST
static func air(d,k): return k!=RELAY and d.types[k].height>0
static func height(d,k): return 0. if k==RELAY else d.types[k].height*.01
static func footprint(d,k): return 2 if k==RELAY else d.types[k].footprint
static func label(d,k): return "Relay" if k==RELAY else d.types[k].name
static func radius(d,k):
    if k==RELAY: return radii[k]*.01
    var p=d.types[k]
    var source=(0 if p.footprint==2 else OUTPOST) if building(p) else (3 if p.height else 2 if p.base==2 else 1)
    return radii[source]*.01

static func keys(types):
    var ids=types.keys()
    ids.sort()
    return ids

static func free_id(types):
    for k in range(FIRST,limit):
        if not types.has(k): return k
    return -1

static func available(types,name_text,except_id=-1):
    for k in types:
        if k!=except_id and types[k].name.nocasecmp_to(name_text)==0: return false
    return name_text.to_lower()!="relay"

static func unique_name(types,source):
    if available(types,source): return source
    for i in range(2,limit+3):
        var suffix=" "+str(i)
        var candidate=source.left(NAME_LIMIT-suffix.length())+suffix
        if available(types,candidate): return candidate
    return ""

static func integer(v,low,high):
    return typeof(v) in [TYPE_INT,TYPE_FLOAT] and is_finite(v) and v>=low and v<=high and int(v)==v

static func clean(text,n):
    if not text is String or text.length()>n or not text or text.strip_edges()!=text: return false
    for i in text.length():
        if text.unicode_at(i)<32: return false
    return true

static func problem(types,partial=false):
    for k in templates:
        if not partial and not types.has(k): return "Missing standard object."
    var used={}
    var total=0
    for k in types:
        var p=types[k]
        if not templates.has(p.base) or (k<FIRST and k!=p.base): return "Invalid object template."
        if not clean(p.name,NAME_LIMIT): return "Give each object a name of up to 32 characters."
        if not available(types,p.name,k): return "Choose a unique name for "+p.name+"."
        for field in fields:
            if not integer(p.get(field[0]),field[1],field[2]): return "Invalid "+field[0]+" on "+p.name+"."
        if building(p):
            if p.speed or p.height or p.cost or p.ticks or p.producer!=-1: return "Invalid building settings."
        else:
            if p.speed<25 or p.ticks<1 or p.income or p.footprint!=1: return "Invalid unit settings."
            if p.height and p.height<100: return "Flight height starts at 1."
            if p.producer>0 and (not types.has(p.producer) or not building(types[p.producer])):
                return "Choose a production building for "+p.name+"."
        if typeof(p.model)==TYPE_OBJECT and not used.has(p.model):
            used[p.model]=true
            total+=p.model.pack_bytes
            if total>Model.PACK_LIMIT: return "Imported models and textures exceed 32 MiB on this map."
    return ""

# Keep immutable M3 resources shared across history entries and serialize each pack only once.
static func write(types):
    var objects=[]
    var assets=[]
    var indices={}
    for k in keys(types):
        var row=types[k].duplicate()
        row.id=k
        if typeof(row.model)==TYPE_OBJECT:
            var model=row.model
            if not indices.has(model):
                var files={}
                for key in model.pack: files[key]=Marshalls.raw_to_base64(model.pack[key])
                indices[model]=assets.size()+4
                assets.append({"file":model.path.get_file(),"data":files})
            row.model=indices[model]
        objects.append(row)
    return {"objects":objects,"assets":assets}

static func read(raw,partial=false):
    var types={}
    var models=[]
    var total=0
    if not raw.get("objects") is Array or raw.objects.size()>=limit: return {"error":"Invalid object list."}
    if not raw.get("assets") is Array or raw.assets.size()>raw.objects.size(): return {"error":"Invalid model list."}
    for a in raw.assets:
        if not a is Dictionary or not clean(a.get("file"),255) or not a.get("data") is Dictionary:
            return {"error":"Invalid model bundle."}
        if a.file!=a.file.get_file() or a.file.get_extension().to_lower()!="m3" or a.data.size()>513:
            return {"error":"Invalid model name or texture count."}
        var files={}
        for key in a.data:
            if key!="mesh" and (not clean(key,1024) or key.get_extension()!="dds" or key!=key.get_file()):
                return {"error":"Invalid material file."}
            if not a.data[key] is String: return {"error":"Invalid model data."}
            var bytes=Marshalls.base64_to_raw(a.data[key])
            total+=bytes.size()
            if not bytes or total>Model.PACK_LIMIT: return {"error":"Missing or oversized M3 data."}
            files[key]=bytes
        var model=Model.new()
        if not model.read_bundle(a.file,files):
            return {"error":"Cannot load "+a.file+" · "+model.error}
        models.append(model)
    var used={}
    for obj in raw.objects:
        if not obj is Dictionary or not integer(obj.get("id"),0,limit-1) or not integer(obj.get("base"),0,OUTPOST):
            return {"error":"Invalid object identifier."}
        var k=int(obj.id)
        if k==RELAY or types.has(k): return {"error":"Duplicate or reserved object number."}
        if not integer(obj.get("model"),-1,3+models.size()) or not integer(obj.get("scale"),25,300) or not integer(obj.get("turns"),0,3):
            return {"error":"Invalid object appearance."}
        var idx=int(obj.model)
        if idx>=4: used[idx]=true
        var p={"name":obj.get("name"),"base":int(obj.base),"model":models[idx-4] if idx>=4 else idx,
            "scale":int(obj.scale),"turns":int(obj.turns)}
        if not clean(p.name,NAME_LIMIT): return {"error":"Invalid object name."}
        for field in fields:
            if not integer(obj.get(field[0]),field[1],field[2]): return {"error":"Invalid "+field[0]+" on "+p.name+"."}
            p[field[0]]=int(obj[field[0]])
        types[k]=p
    if used.size()!=models.size(): return {"error":"Unused model bundle."}
    var err=problem(types,partial)
    return {"error":err} if err else {"types":types}

static func submit(types):
    for k in types:
        var p=types[k]
        BreakwaterSim.dispatch(DEFINE,k,p.base,0,0)
        for i in fields.size():
            var key=fields[i][0]
            if p[key]!=templates[p.base][key]:
                BreakwaterSim.dispatch(PROPERTY,k,i,p[key],0)

# One portable object, plus its non-core production building. IDs in the package are local.
static func collect(types,k):
    var p=types[k].duplicate()
    var subset={FIRST:p}
    if p.producer>0:
        subset[FIRST+1]=types[p.producer].duplicate()
        p.producer=FIRST+1
    return subset

static func encode_type(subset):
    var raw=write(subset)
    raw.format="Breakwater object"
    raw.version=1
    return JSON.stringify(raw,"\t")

static func load_type(path):
    var f=FileAccess.open(path,FileAccess.READ)
    if not f or f.get_length()>MAP_LIMIT: return {"error":"Missing or oversized object file."}
    var reader=JSON.new()
    if reader.parse(f.get_as_text())!=OK: return {"error":"Invalid JSON object."}
    var raw=reader.data
    if not raw is Dictionary or raw.get("format")!="Breakwater object" or raw.get("version")!=1:
        return {"error":"Choose a .bwobject file."}
    var result=read(raw,true)
    if result.has("error"): return result
    var subset=result.types
    if subset.has(FIRST):
        var prod=subset[FIRST].producer
        if prod<=0 and subset.size()==1: return result
        if prod==FIRST+1 and subset.size()==2: return result
    return {"error":"Expected one object and its optional production building."}

# Reserve all slots on a copy. A failed import cannot overwrite a local object or leave an orphan factory.
static func merge(types,subset):
    var next=types.duplicate(true)
    var p=subset[FIRST].duplicate()
    if p.producer>0:
        var factory=subset[FIRST+1].duplicate()
        p.producer=next.find_key(factory) if next.values().has(factory) else free_id(next)
        if p.producer<0: return {"error":"No free slots for the producing building."}
        if not next.has(p.producer):
            factory.name=unique_name(next,factory.name)
            next[p.producer]=factory
    var k=free_id(next)
    if k<0: return {"error":"No free slots for another object."}
    p.name=unique_name(next,p.name)
    next[k]=p
    var err=problem(next)
    return {"error":err} if err else {"types":next,"id":k}
