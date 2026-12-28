extends RefCounted
## Fields are shared by the inspector, file validator and compiler. Wire IDs start at one.
const Obj=preload("res://objects.gd")
const LIMIT=32
const CHECKS=4
const ACTIONS=6
const EVENTS=[
    ["Mission starts"],["Time reached","seconds"],["Every interval","seconds"],
    ["Relay captured","team"],["Unit enters area","team","cell","radius"],
    ["Blue reaches kill count","kills"],["Unit destroyed","team","kind"],
    ["Blue finishes training","trained"],["Conditions become true"]]
const TESTS=[
    ["Relay owner","owner"],["Blue alloy at least","alloy"],
    ["Living units at least","team","kind","count"],["Living units at most","team","kind","count"],
    ["Blue kills at least","kills"],["Core health below","team","percent"],
    ["Switch is","flag","state"],["Time elapsed at least","seconds"],["Unit in area","team","cell","radius"]]
const EFFECTS=[
    ["Set objective","text"],["Complete objective"],["Display message","text"],
    ["Grant blue alloy","alloy"],["Send reinforcements","team","quantity","mobile","cell"],
    ["Attack-move army","team","cell"],["Set switch","flag","state"],["End mission","winner","text"]]
const BLOCKS=[EVENTS,TESTS,EFFECTS]
const TITLES=["Event","Condition","Action"]
const FIELDS={
    "team":["Team",1,2,1],"owner":["Control",0,2,1],"winner":["Outcome",1,2,1],
    "kind":["Object type",1,24,1],"mobile":["Unit type",1,24,1],"trained":["Unit type",1,24,1],
    "seconds":["Seconds",1,3600,15],"cell":["Target cell",0,967,462],"radius":["Radius in tiles",1,12,3],
    "kills":["Kills",1,999,5],"alloy":["Alloy",1,9999,100],"count":["Count",0,14,1],
    "percent":["Health (%)",1,100,50],"flag":["Switch",1,8,1],"state":["Value",0,1,1],
    "quantity":["Quantity",1,6,2],"text":["Mission text",1,64,"Secure the relay"]}
const OPTIONS={"team":["Blue","Red"],"owner":["Neutral","Blue","Red"],"winner":["Victory","Defeat"],"state":["Off","On"]}
const KINDS=["kind","mobile","trained"]

static func fresh(section,op):
    var t={"op":op}
    for key in BLOCKS[section][op-1].slice(1): t[key]=FIELDS[key][3]
    if section==2 and op==3: t.text="Reinforcements have arrived"
    if section==2 and op==8: t.text="Mission complete"
    return t

static func new_rule():
    return {"name":"New trigger","enabled":true,"once":true,"any":false,
        "event":fresh(0,1),"conditions":[],"actions":[fresh(2,1)]}

static func kinds(types,key):
    var ids=[]
    for k in Obj.keys(types):
        if k==0 or key!="kind" and not types[k].speed: continue
        if key=="trained" and types[k].producer<0: continue
        ids.append(k)
    return ids

static func valid_term(types,section,t):
    if not t is Dictionary or not Obj.integer(t.get("op"),1,BLOCKS[section].size()): return false
    var schema=BLOCKS[section][int(t.op)-1]
    if t.size()!=schema.size(): return false
    for key in schema.slice(1):
        var v=t.get(key)
        var f=FIELDS[key]
        if key=="text":
            if not Obj.clean(v,f[2]): return false
        elif not Obj.integer(v,f[1],f[2]) or key in KINDS and int(v) not in kinds(types,key): return false
    return true

static func problem(types,rules,waves):
    if not waves is bool or not rules is Array or rules.size()>LIMIT: return "Invalid mission settings or more than 32 triggers."
    var names=[]
    for i in rules.size():
        var r=rules[i]
        var hint="Trigger %d  ·  "%(i+1)
        if not r is Dictionary or not Obj.clean(r.get("name"),32) or r.name.to_lower() in names:
            return hint+"Choose a unique name of up to 32 characters."
        names.append(r.name.to_lower())
        for key in ["enabled","once","any"]:
            if not r.get(key) is bool: return hint+"Invalid trigger options."
        if not valid_term(types,0,r.get("event")): return hint+"Check the event and its unit type."
        if not r.get("conditions") is Array or r.conditions.size()>CHECKS: return hint+"Use up to four conditions."
        if not r.conditions and r.event.op==9: return hint+"Add a condition for this event."
        if not r.get("actions") is Array or r.actions.size()<1 or r.actions.size()>ACTIONS: return hint+"Use one to six actions."
        for j in r.conditions.size():
            if not valid_term(types,1,r.conditions[j]): return hint+"Check condition %d."%(j+1)
        for j in r.actions.size():
            if not valid_term(types,2,r.actions[j]): return hint+"Check action %d, its text and unit type."%(j+1)
            if r.actions[j].op==8 and j+1<r.actions.size(): return hint+"Move End mission to the last action."
    return ""

static func references(rules,id):
    for r in rules:
        for t in [r.event]+r.conditions+r.actions:
            for key in KINDS:
                if t.get(key)==id: return r.name
    return ""

static func normalized(rules):
    # JSON numbers arrive as floats. Keep the editable document and its history integer-only.
    var out=[]
    for source in rules:
        var r=new_rule()
        for key in r: r[key]=source[key]
        for t in [r.event]+r.conditions+r.actions:
            for key in t:
                if key!="text": t[key]=int(t[key])
        out.append(r)
    return out

static func title(section,t):
    return BLOCKS[section][t.op-1][0]

static func describe(types,section,t):
    var parts=[]
    for key in BLOCKS[section][t.op-1].slice(1):
        var v=t[key]
        if key in KINDS: parts.append(types[v].name)
        elif key in OPTIONS: parts.append(OPTIONS[key][v-FIELDS[key][1]])
        elif key=="cell": parts.append("(%d, %d)"%[v%44,v/44])
        elif key=="radius": parts.append("radius %d"%v)
        elif key=="seconds": parts.append("%d s"%v)
        elif key=="percent": parts.append("%d%%"%v)
        elif key=="flag": parts.append("#%d"%v)
        elif key=="quantity": parts.append("×%d"%v)
        else: parts.append(str(v))
    return "  ·  ".join(parts)

static func send(section,t):
    var args=[0,0,0]
    if section==2 and t.op==5:
        args=[10*t.quantity+t.team,t.mobile,t.cell]
    else:
        var index=0
        for key in BLOCKS[section][t.op-1].slice(1):
            if key!="text":
                args[index]=t[key]
                index+=1
    BreakwaterSim.dispatch(19+section,t.op,args[0],args[1],args[2])

static func submit(d):
    BreakwaterSim.dispatch(22,int(not d.waves),0,0,0)
    for r in d.triggers:
        BreakwaterSim.dispatch(18,int(r.enabled)+2*int(r.once)+4*int(r.any),0,0,0)
        send(0,r.event)
        for t in r.conditions: send(1,t)
        for t in r.actions: send(2,t)

static func message(d,id):
    var index=int(id)-1
    if index<0 or not d or index/ACTIONS>=d.triggers.size(): return ""
    var actions=d.triggers[index/ACTIONS].actions
    return actions[index%ACTIONS].get("text","") if index%ACTIONS<actions.size() else ""
