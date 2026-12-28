extends RefCounted
## Version 4 adds declarative mission rules. Tiles are centered on half-integer world coordinates.
const Obj=preload("res://objects.gd")
const Triggers=preload("res://triggers.gd")
const W=44
const H=22
const LIMIT=14
const COLORS=["197f9b","86b761","efc980","647e89","48536a","c5894f"]
const BEGIN=9
const PAINT=10
const PLACE=11
const PLAY=12

static func inside(p): return p.x>=0 and p.y>=0 and p.x<W and p.y<H
static func point(p): return Vector3(p.x+.5-W*.5,0,p.y+.5-H*.5)
static func cell(v): return Vector2i(floori(v.x+W*.5),floori(v.y+H*.5))
static func blocked(t): return t==0 or t==4
static func pos(u): return Vector2i(u[2],u[3])
static func relay(d):
    for u in d.units:
        if u[0]==4: return point(pos(u))
    return Vector3.ZERO

static func create(starter=true):
    var d={"waves":true,"triggers":[],"types":Obj.defaults(),"book":Obj.Gear.presets(),"tiles":[],"props":[],"units":[[0,1,5,10],[0,2,38,10],[4,0,22,10]]}
    for y in H:
        var row=[]
        var decor=[]
        for x in W:
            var t=1
            var i=mini(x,W-1-x)
            var j=mini(y,H-1-y)
            if starter:
                if i+j<5 or j==0 or (j<3 and i in [11,12,13,14]): t=0
                elif i+j<7 or j==1 or i==0: t=2
                elif j in [9,10,11] or (i>2 and i<8 and j>7): t=3
                elif absf(j-5-.24*absf(13-i))<.95 or i in [8,9] and j>=6: t=2
                if j in [3,4] and i in [5,6,7] or j==7 and i in [15,16,17]: t=4
                if i in [12,13]:
                    t=5 if j>=9 or j in [5,6] else 0
            row.append(t)
            decor.append(0)
        d.tiles.append(row)
        d.props.append(decor)
    for team in [1,2]:
        for unit in ([[1,9,9],[1,9,11],[2,9,13],[3,7,8]] if starter else [[1,9,10]]):
            d.units.append([unit[0],team,unit[1] if team==1 else W-1-unit[1],unit[2]])
    if starter:
        for p in [[3,5,1],[4,4,1],[3,15,1],[5,17,1],[7,16,1],[9,3,2],[10,4,2],
                [16,3,1],[17,4,1],[19,16,2],[18,17,2],[16,16,1],[3,7,3],[4,7,3],
                [16,12,4],[10,7,4],[10,15,1],[20,3,1],[19,4,1]]:
            for x in [p[0],W-p[0]-1]: d.props[p[1]][x]=p[2]
    return d

# A draft may temporarily be unplayable. Save it and explain the first conflict before Test.
static func issue(d):
    var err=Obj.problem(d.types,d.book)
    if err: return err
    err=Triggers.problem(d.types,d.triggers,d.waves)
    if err: return err
    var counts=[0,0,0]
    var fixed=[0,0,0]
    for i in d.units.size():
        var u=d.units[i]
        var p=pos(u)
        var k=u[0]
        var r=Obj.footprint(d,k)
        if k in [0,4]: fixed[u[1]]+=1
        else: counts[u[1]]+=1
        if counts[u[1]]>LIMIT: return "Use at most 14 units per team."
        if not inside(p-Vector2i(r,r)) or not inside(p+Vector2i(r,r)):
            return "Move the %s at %s away from the edge."%[Obj.label(d,k),p]
        if not Obj.air(d,k):
            for y in range(p.y-r,p.y+r+1):
                for x in range(p.x-r,p.x+r+1):
                    if blocked(d.tiles[y][x]):
                        return "Clear %d × %d land around the %s at %s."%[2*r+1,2*r+1,Obj.label(d,k),p]
        for j in i:
            var b=d.units[j]
            if Obj.air(d,k)!=Obj.air(d,b[0]): continue
            if p.distance_to(pos(b))<Obj.radius(d,k)+Obj.radius(d,b[0])-.00001:
                return "Move the %s at %s away from the %s."%[Obj.label(d,k),p,Obj.label(d,b[0])]
    if fixed!=[1,1,1]: return "Place one relay and a core for each side."
    return ""

static func write_rows(rows):
    var encoded=[]
    for row in rows:
        var line=""
        for value in row: line+=str(value)
        encoded.append(line)
    return encoded

static func encode(d):
    var raw=Obj.write(d.types,d.book)
    raw.merge({"format":"Breakwater","version":4,"waves":d.waves,"triggers":d.triggers,"terrain":write_rows(d.tiles),
        "decoration":write_rows(d.props),"units":d.units})
    return JSON.stringify(raw,"\t")

# Stage beside the destination so a failed write cannot truncate the previous revision.
static func save_map(path,d):
    var problem=Obj.problem(d.types,d.book)
    if not problem: problem=Triggers.problem(d.types,d.triggers,d.waves)
    if problem: return problem
    return save_document(path,encode(d))

static func save_document(path,text):
    var full=ProjectSettings.globalize_path(path)
    var tmp=full+".%s.tmp"%OS.get_process_id()
    var file=FileAccess.open(tmp,FileAccess.WRITE)
    if not file: return "Cannot write here. Choose a different folder."
    file.store_string(text)
    file.flush()
    var ok=file.get_error()==OK
    file.close()
    if not ok or DirAccess.rename_absolute(tmp,full)!=OK:
        DirAccess.remove_absolute(tmp)
        return "Save failed. Check disk space and folder permissions."
    return ""

static func decode_rows(rows,largest):
    var out=[]
    if not rows is Array or rows.size()!=H: return []
    for line in rows:
        if not line is String or line.length()!=W: return []
        var row=[]
        for x in W:
            var v=line.unicode_at(x)-48
            if v<0 or v>largest: return []
            row.append(v)
        out.append(row)
    return out

static func read_map(path):
    var file=FileAccess.open(path,FileAccess.READ)
    if not file: return {"error":"Cannot open this map."}
    if file.get_length()>Obj.MAP_LIMIT: return {"error":"Map exceeds the 46 MiB limit."}
    var reader=JSON.new()
    if reader.parse(file.get_as_text())!=OK: return {"error":"Map contains invalid JSON."}
    var raw=reader.data
    if not raw is Dictionary or raw.get("format")!="Breakwater" or not Obj.integer(raw.get("version"),1,4):
        return {"error":"Choose a version 1, 2, 3 or 4 Breakwater map."}
    var types=Obj.defaults()
    var book=Obj.Gear.presets()
    if raw.version>=2:
        var result=Obj.read(raw)
        if result.has("error"): return result
        types=result.types
        book=result.book
    var tiles=decode_rows(raw.get("terrain"),5)
    var props=decode_rows(raw.get("decoration"),4)
    if not tiles or not props: return {"error":"Invalid terrain or scenery grid."}
    var units=[]
    if not raw.get("units") is Array or raw.units.size()>31: return {"error":"Invalid starting army."}
    for item in raw.units:
        if not item is Array or item.size()!=4: return {"error":"Invalid placement record."}
        var u=[]
        for v in item:
            if typeof(v) not in [TYPE_FLOAT,TYPE_INT] or not is_finite(v) or v<0 or v>44 or int(v)!=v:
                return {"error":"Invalid unit value."}
            u.append(int(v))
        if (u[0]!=4 and not types.has(u[0])) or (raw.version==1 and u[0]>4) or u[1]>2 or (u[0]==4)!=(u[1]==0) or not inside(pos(u)):
            return {"error":"Unknown unit, team or cell."}
        units.append(u)
    var rules=raw.get("triggers") if raw.version>=4 else []
    var waves=raw.get("waves") if raw.version>=4 else true
    var invalid=Triggers.problem(types,rules,waves)
    if invalid: return {"error":invalid}
    return {"data":{"triggers":Triggers.normalized(rules),"waves":waves,"types":types,"book":book,"tiles":tiles,"props":props,"units":units}}

# Transfer horizontal runs through the local extension. Only PLAY replaces the simulation.
static func launch(d):
    if issue(d): return {}
    BreakwaterSim.dispatch(BEGIN,0,0,0,0)
    Obj.submit(d.types,d.book)
    for y in H:
        var first=0
        for end in range(1,W+1):
            if end<W and d.tiles[y][end]==d.tiles[y][first]: continue
            BreakwaterSim.dispatch(PAINT,end-first,d.tiles[y][first],first,y)
            first=end
    for u in d.units: BreakwaterSim.dispatch(PLACE,u[1],u[0],u[2],u[3])
    Triggers.submit(d)
    var snapshot=JSON.parse_string(BreakwaterSim.dispatch(PLAY,0,0,0,0))
    return snapshot if snapshot.result==0 else {}
