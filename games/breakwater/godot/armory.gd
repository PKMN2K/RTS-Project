extends RefCounted
## Map-local presets and display units. The native catalog owns the field bounds.
const POWER=16
const CAST=17
const MAX_ITEMS=64
const KEYS=["Z","X","C"]
const SHOTS=["Beam","Bolt","Mortar shell","Missile"]
const EFFECTS=["Weapon","Lightning","Repair","Shield","Stasis","Push","Pull","Overdrive"]
const AIMS=["Single target","Area on map","Caster"]
const TINTS=["Team color","Cyan","Amber","Violet","Mint","Coral","Lime","Ice"]
const HUES=["64e6ff","40d6ff","ffb453","bba0ff","62f0bb","ff7463","bcf268","ccefff"]
const VISUALS=[["width",40,250],["tail",0,250],["curve",0,600]]
const WEAPON_KEYS=["width","tail","curve","shot","velocity","blast","falloff","tint","damage","reach","delay","targets"]
const HELP=[
    "Fires automatically at enemies in range.",
    "Strikes enemies for damage reduced by armor.",
    "Restores friendly health up to its maximum.",
    "Absorbs damage after armor. A stronger barrier stays.",
    "Suspends enemy movement, attacks and casting.",
    "Sweeps enemies away from the caster until blocked.",
    "Draws enemies toward the caster until blocked.",
    "Increases the speed of friendly mobile units."
]
const ALLIES=[2,3,7]
const TIMED=[3,4,7]
const FORCE=[5,6]
const UNIT=0
const AREA=1
const SELF=2

static func weapon(title,shot,damage,reach,delay,targets,velocity,blast,falloff,tint):
    return {"name":title,"effect":0,"width":100,"tail":100,"curve":280 if shot in [2,3] else 0,"shot":shot,"velocity":velocity,"blast":blast,"falloff":falloff,
        "tint":tint,"damage":damage,"reach":reach,"delay":delay,"targets":targets}

static func ability(title,effect,amount,aim,blast,delay,cost,duration,tint):
    return {"name":title,"effect":effect,"power":amount,"reach":1200,"delay":delay,
        "blast":blast,"duration":duration,"cost":cost,"targets":3,"aim":aim,"tint":tint}

static func presets():
    return {
        1:weapon("Prism lance",0,18,770,9,3,2000,0,50,1),
        2:weapon("Helix cannon",1,16,840,6,3,1400,150,35,4),
        3:weapon("Solar mortar",2,48,1100,24,1,800,325,65,2),
        4:weapon("Comet missile",3,31,960,15,2,1250,200,50,5),
        5:ability("Arc lightning",1,65,AREA,310,40,25,10,3),
        6:ability("Repair wave",2,75,AREA,375,55,30,10,4),
        7:ability("Phase shield",3,95,SELF,0,65,25,45,1),
        8:ability("Time lock",4,1,UNIT,220,75,35,32,7),
        9:ability("Kinetic push",5,360,SELF,800,40,25,10,2),
        10:ability("Gravity pull",6,300,AREA,380,50,25,10,3),
        11:ability("Overdrive",7,75,SELF,0,65,20,45,6)
    }

static func slots(p): return [p.weapon]+p.slots
static func hue(item,team=1):
    return Color("ff7463" if not item.tint and team==2 else HUES[item.tint])

static func factor(key,effect):
    if key in ["reach","velocity","blast","curve"] or (key=="power" and effect in FORCE): return 100.
    if key in ["delay","duration"]: return 10.
    return 1.

static func value(item,key):
    return String.num(item[key]/factor(key,item.get("effect",0)),2).trim_suffix(".0")

static func summary(a):
    if not a.effect: return "%s    •    %s damage/s"%[SHOTS[a.shot],String.num(10.*a.damage/a.delay,1)]
    var amount=[""," damage"," health"," shield"," s frozen"," cells pushed"," cells pulled","% speed"]
    return value(a,"duration" if a.effect==4 else "power")+amount[a.effect]+"    •    "+value(a,"delay")+" s cooldown"

static func effective(types,book):
    var result=types.duplicate(true)
    for p in result.values():
        if p.weapon:
            var w=book[p.weapon]
            for key in WEAPON_KEYS: p[key]=w[key]
    return result
