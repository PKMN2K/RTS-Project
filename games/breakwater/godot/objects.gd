extends RefCounted
## Numeric IDs survive renames and deletions. Only the display layer handles names and models.
const Gear=preload("res://armory.gd")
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
static var powers=[]
static var guns=[]
static var templates={}
static var radii=[]
static var limit=0

static func defaults():
    if not templates:
        var db=JSON.parse_string(BreakwaterSim.dispatch(LIBRARY,0,0,0,0))
        limit=int(db.limit)
        fields=db.fields
        powers=db.powers
        guns=fields.filter(func(f): return f[0] in Gear.WEAPON_KEYS)+Gear.VISUALS
        for a in db.templates:
            var k=int(a[0])
            radii.append(int(a[2]))
            if k==RELAY: continue
            var p={"weapon":0,"slots":[0,0,0],"base":k,"name":a[1],"model":-1 if k!=OUTPOST else 0,"scale":100,"turns":0}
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
    for i in range(2,maxi(limit,Gear.MAX_ITEMS)+3):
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

static func gear_id(book):
    for k in range(1,Gear.MAX_ITEMS+1):
        if not book.has(k): return k
    return -1

static func gear_problem(types,book):
    for k in book:
        var a=book[k]
        if not clean(a.name,NAME_LIMIT) or not available(book,a.name,k):
            return "Each weapon and ability needs a unique name of up to 32 characters."
        for f in (powers if a.effect else guns):
            var key=f[0]
            if not integer(a.get(key),f[1],f[2]): return "Check "+key+" on "+a.name+"."
        if not a.targets: return "Choose targets for "+a.name+"."
        if a.effect:
            if a.aim==Gear.AREA and not a.blast: return a.name+" needs an area radius."
            if a.aim==Gear.SELF and not a.blast and a.effect not in Gear.ALLIES:
                return "Give "+a.name+" a radius so it can reach enemies."
            if a.effect==7 and a.power>300: return "Maximum boost is 300%."
            if a.effect in Gear.FORCE and a.power>1200: return "Maximum displacement is 12 cells."
    for p in types.values():
        if p.weapon and (not book.has(p.weapon) or book[p.weapon].effect): return "Missing weapon for "+p.name+"."
        if p.slots.size()!=3: return "Invalid ability slots."
        for id in p.slots:
            if not id: continue
            if not book.has(id) or not book[id].effect: return "Missing ability for "+p.name+"."
            if p.slots.count(id)>1: return "Assign "+book[id].name+" only once on "+p.name+"."
            if book[id].cost>p.energy: return "Increase "+p.name+"’s energy to use "+book[id].name+"."
            if book[id].aim==Gear.SELF and not book[id].blast:
                if not (book[id].targets & (2 if p.height else 1)): return book[id].name+" cannot target "+p.name+"."
                if building(p) and book[id].effect==7: return "A building cannot boost its own speed."
    return ""

static func problem(types,book,partial=false):
    var gear=gear_problem(types,book)
    if gear: return gear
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

static func encode_asset(model):
    var files={}
    for key in model.pack: files[key]=Marshalls.raw_to_base64(model.pack[key])
    var asset={"file":model.path.get_file(),"data":files}
    if model.routes or model.paint: asset.setup={"routes":model.routes,"paint":model.paint}
    return asset

static func decode_asset(a,total=0):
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
    if not model.read_bundle(a.file,files,a.get("setup",{})):
        return {"error":"Cannot load "+a.file+" · "+model.error}
    return {"model":model}

# Keep immutable M3 resources shared across history entries and serialize each pack only once.
static func write(types,book):
    var objects=[]
    var assets=[]
    var indices={}
    for k in keys(types):
        var row=types[k].duplicate()
        row.id=k
        if typeof(row.model)==TYPE_OBJECT:
            var model=row.model
            if not indices.has(model):
                indices[model]=assets.size()+4
                assets.append(encode_asset(model))
            row.model=indices[model]
        objects.append(row)
    var records=[]
    for k in keys(book):
        var item=book[k].duplicate()
        item.id=k
        records.append(item)
    return {"objects":objects,"assets":assets,"armory":records}

static func read(raw,partial=false):
    var types={}
    var legacy=raw.version<(2 if partial else 3)
    var book={} if partial or not legacy else Gear.presets()
    if not legacy:
        if not raw.get("armory") is Array or raw.armory.size()>Gear.MAX_ITEMS: return {"error":"Invalid armory."}
        for row in raw.armory:
            if not row is Dictionary or not integer(row.get("id"),1,Gear.MAX_ITEMS) or not integer(row.get("effect"),0,7):
                return {"error":"Invalid weapon or ability."}
            var k=int(row.id)
            if book.has(k): return {"error":"Duplicate equipment ID."}
            var item={"name":row.get("name"),"effect":int(row.effect)}
            for f in (powers if item.effect else guns):
                if not integer(row.get(f[0]),f[1],f[2]): return {"error":"Invalid equipment field "+f[0]+"."}
                item[f[0]]=int(row[f[0]])
            if not clean(item.name,NAME_LIMIT): return {"error":"Invalid equipment name."}
            book[k]=item
    var models=[]
    var total=0
    if not raw.get("objects") is Array or raw.objects.size()>=limit: return {"error":"Invalid object list."}
    if not raw.get("assets") is Array or raw.assets.size()>raw.objects.size(): return {"error":"Invalid model list."}
    for a in raw.assets:
        var loaded=decode_asset(a,total)
        if loaded.has("error"): return loaded
        var model=loaded.model
        total+=model.pack_bytes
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
        var p={"weapon":0,"slots":[0,0,0],"name":obj.get("name"),"base":int(obj.base),"model":models[idx-4] if idx>=4 else idx,
            "scale":int(obj.scale),"turns":int(obj.turns)}
        if not clean(p.name,NAME_LIMIT): return {"error":"Invalid object name."}
        if not templates.has(p.base): return {"error":"Invalid base."}
        if not legacy:
            if not integer(obj.get("weapon"),0,Gear.MAX_ITEMS) or not obj.get("slots") is Array or obj.slots.size()!=3:
                return {"error":"Invalid loadout."}
            p.weapon=int(obj.weapon)
            for j in 3:
                if not integer(obj.slots[j],0,Gear.MAX_ITEMS): return {"error":"Invalid ability ID."}
                p.slots[j]=int(obj.slots[j])
        for field in fields:
            if legacy and field[0] in ["shot","velocity","blast","falloff","tint","energy","regen"]:
                p[field[0]]=templates[p.base][field[0]]
                continue
            if not integer(obj.get(field[0]),field[1],field[2]): return {"error":"Invalid "+field[0]+" on "+p.name+"."}
            p[field[0]]=int(obj[field[0]])
        types[k]=p
    if used.size()!=models.size(): return {"error":"Unused model bundle."}
    var err=problem(types,book,partial)
    return {"error":err} if err else {"types":types,"book":book}

static func submit(source,book):
    var types=Gear.effective(source,book)
    for k in types:
        var p=types[k]
        BreakwaterSim.dispatch(DEFINE,k,p.base,0,0)
        for i in fields.size():
            var key=fields[i][0]
            if p[key]!=templates[p.base][key]:
                BreakwaterSim.dispatch(PROPERTY,k,i,p[key],0)
        for slot in 3:
            if not p.slots[slot]: continue
            var a=book[p.slots[slot]]
            for i in powers.size(): BreakwaterSim.dispatch(Gear.POWER,k,slot,i,a[powers[i][0]])

# One portable object, plus its non-core production building. IDs in the package are local.
static func collect(types,k,book):
    var p=types[k].duplicate(true)
    var subset={FIRST:p}
    if p.producer>0:
        subset[FIRST+1]=types[p.producer].duplicate(true)
        p.producer=FIRST+1
    var deps={}
    for obj in subset.values():
        for id in Gear.slots(obj):
            if id: deps[id]=book[id].duplicate()
    return {"types":subset,"book":deps}

static func encode_type(package):
    var raw=write(package.types,package.book)
    raw.format="Breakwater object"
    raw.version=2
    return JSON.stringify(raw,"\t")

static func load_type(path):
    var f=FileAccess.open(path,FileAccess.READ)
    if not f or f.get_length()>MAP_LIMIT: return {"error":"Missing or oversized object file."}
    var reader=JSON.new()
    if reader.parse(f.get_as_text())!=OK: return {"error":"Invalid JSON object."}
    var raw=reader.data
    if not raw is Dictionary or raw.get("format")!="Breakwater object" or not integer(raw.get("version"),1,2):
        return {"error":"Choose a .bwobject file."}
    var result=read(raw,true)
    if result.has("error"): return result
    var subset=result.types
    if subset.has(FIRST):
        var prod=subset[FIRST].producer
        if (prod<=0 and subset.size()==1) or (prod==FIRST+1 and subset.size()==2):
            if collect(subset,FIRST,result.book).book.size()==result.book.size(): return result
    return {"error":"Expected one object with only its dependencies."}

# Reserve everything on copies. A failed import leaves no orphan building, weapon or ability.
static func merge(types,package,original):
    var next=types.duplicate(true)
    var book=original.duplicate(true)
    var remap={0:0}
    for id in package.book:
        var item=package.book[id].duplicate()
        var found=book.find_key(item)
        if found==null:
            found=gear_id(book)
            if found<0: return {"error":"No room for the imported equipment."}
            item.name=unique_name(book,item.name)
            book[found]=item
        remap[id]=found
    var subset=package.types.duplicate(true)
    for obj in subset.values():
        obj.weapon=remap[obj.weapon]
        for i in 3: obj.slots[i]=remap[obj.slots[i]]
    var p=subset[FIRST]
    if p.producer>0:
        var factory=subset[FIRST+1]
        p.producer=next.find_key(factory) if next.values().has(factory) else free_id(next)
        if p.producer<0: return {"error":"No free slots for the producing building."}
        if not next.has(p.producer):
            factory.name=unique_name(next,factory.name)
            next[p.producer]=factory
    var k=free_id(next)
    if k<0: return {"error":"No free slots for another object."}
    p.name=unique_name(next,p.name)
    next[k]=p
    var err=problem(next,book)
    return {"error":err} if err else {"types":next,"id":k,"book":book}
