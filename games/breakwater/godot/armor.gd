extends Node3D
## Positive X is the front of the vehicle. Only the rendering layer interpolates headings.
const Batch=preload("res://facets.gd")
const UP=Vector3.UP
const DARK=Color("142639")
const FRAME=Color("314359")
const PLATE=Color("d8e3df")
const PAINT=[Color("000000"),Color("0088e4"),Color("e63928")]
const EDGE=[Color("000000"),Color("44e4ff"),Color("ff7543")]
var uid:int
var serial:int
var team:int
var kind:int
var hp:int
var max_hp:int
var moving=false
var aim:float
var last:Vector3
var goal:Vector3
var chassis
var turret
var selection
var recoil:=0.
var beacon
var propeller
var lamps
var shade

func set_up(row):
    uid=int(row[0])
    serial=int(row[1])
    team=int(row[2])
    kind=int(row[3])
    max_hp=int(row[8])
    hp=int(row[7])
    goal=Vector3(row[4]*.01,0,row[5]*.01)
    position=goal
    last=goal
    aim=-row[6]*.001
    var base=Batch.new()
    var gun=Batch.new()
    var light=Batch.new()
    var dark=Batch.new()
    var glass=StandardMaterial3D.new()
    glass.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    glass.vertex_color_use_as_albedo=true
    glass.vertex_color_is_srgb=true
    glass.cull_mode=BaseMaterial3D.CULL_DISABLED
    if kind:
        vehicle(base,gun,light,kind==2)
        var highlight=Batch.new()
        var r=1.12 if kind==2 else .97
        highlight.ring(UP*.094,r,.11,Color("122f41"),40)
        highlight.ring(UP*.101,r-.02,.067,Color("87faff"),40)
        selection=highlight.build(self,glass,false)
        selection.visible=false
        dark.cyl(UP*.057,r*.87,.006,Color("504530"),14)
    else:
        core(base,gun,light)
        dark.cyl(UP*.026,2.48,.018,Color("514531"),12)
    var sm=StandardMaterial3D.new()
    sm.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
    sm.albedo_color=Color("12203080")
    sm.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    shade=dark.build(self,sm,false)
    chassis=base.build(self)
    if kind: chassis.rotation.y=aim
    turret=gun.build(self)
    turret.rotation.y=aim
    lamps=light.build(chassis,glass,false)
    if kind==1: shade.scale.z=.81

func vehicle(base,gun,light,heavy):
    var paint=PAINT[team]
    var glow=EDGE[team]
    var width=.61 if heavy else .47
    var len=1.68 if heavy else 1.30
    var deck=.56 if heavy else .45
    for k in [-1,1]:
        var flank=Vector3(-.05,.085,k*width)
        base.box(flank,Vector3(len,.31,.39),DARK,.12)
        base.box(flank+UP*.26,Vector3(len+.035,.14,.405),paint,.097)
        base.box(flank+UP*.39,Vector3(.33,.02,.37),PLATE,.025)
        for i in 3:
            base.box(flank+Vector3(-len*.30+i*.11,.405,0),Vector3(.058,.025,.25),FRAME)
        light.box(flank+Vector3(-len*.5,.22,0),Vector3(.04,.096,.23),Color("ffcb55"))
        light.box(flank+Vector3(len*.49,.33,0),Vector3(.068,.07,.21),Color("fffdb8"))
        if heavy:
            for i in 4:
                base.box(flank+Vector3(-.49+i*.34,.07,k*.195),Vector3(.22,.16,.055),FRAME,.02)
    base.box(Vector3(-.05,.16,0),Vector3(len*.92,deck-.14,width*1.88),FRAME,.16)
    base.box(Vector3(.03,deck-.09,0),Vector3(len*.95,.22,width*1.86),paint,.17,0,.84)
    base.box(Vector3(len*.31,deck+.13,0),Vector3(.28,.02,.34),PLATE,.04)
    base.cyl(UP*(deck+.125),width*.77,.095,DARK,10)
    var p=Vector3(-.09,deck+.214,0)
    gun.box(p,Vector3(width*1.66,.32,width*1.49),paint,.13,0,.8)
    gun.box(p+UP*.32,Vector3(width,.04,width*1.14),PLATE,.072)
    gun.box(p+Vector3(-.08,.36,0),Vector3(.22,.058,.33),DARK,.029)
    gun.box(p+Vector3(-.09,.42,0),Vector3(.13,.014,.26),glow)
    var n=2 if heavy else 1
    for i in n:
        var b=p+Vector3(.68,.087,(i-.5)*.31 if heavy else 0.)
        gun.box(b,Vector3(1.02,.14,.156),DARK,.022)
        gun.box(b+Vector3(.045,.095,0),Vector3(.42,.082,.14),PLATE,.018)
        gun.box(b+Vector3(.46,-.037,0),Vector3(.25,.22,.218),FRAME,.03)
        gun.box(b+Vector3(.55,-.019,0),Vector3(.08,.185,.17),glow,.012)
    if heavy:
        gun.cyl(p+Vector3(-.32,.26,.2),.031,.62,DARK,5)
        gun.cyl(p+Vector3(-.32,.88,.2),.048,.06,glow,5)

func core(base,gun,light):
    var paint=PAINT[team]
    var glow=EDGE[team]
    base.cyl(UP*.045,2.34,.24,DARK,12,2.13)
    base.cyl(UP*.29,2.13,.14,FRAME,12)
    base.cyl(UP*.426,1.88,.115,paint,12)
    base.cyl(UP*.54,1.59,.47,DARK,8,1.43,PI/8)
    for i in 8:
        var a=TAU*i/8
        var dir=Vector3.RIGHT.rotated(UP,a)
        var pos=dir*1.61+UP*.31
        base.box(pos,Vector3(1.2,.65,1.06),FRAME,.16,a,.82)
        base.box(pos+UP*.62,Vector3(.95,.18,.87),paint,.12,a,.93)
        base.box(pos+UP*.80,Vector3(.75,.06,.62),PLATE,.08,a)
        light.box(pos+UP*.68+dir*.475,Vector3(.064,.125,.59),glow,.03,a)
        if i%2:
            var socket=pos+UP*.86
            base.cyl(socket,.35,.72,DARK,8,.29)
            light.cyl(socket+UP*.72,.24,.19,glow,8)
            base.cyl(socket+UP*.91,.31,.24,paint,8,.25)
            base.cyl(socket+UP*1.15,.16,.08,PLATE,8)
        else:
            for j in 3:
                base.box(pos+UP*.867+dir*(.15*j-.15),Vector3(.078,.05,.46),FRAME,0.,a)
    base.cyl(UP*1.01,1.32,.32,paint,8,1.15,PI/8)
    base.cyl(UP*1.33,1.06,.12,PLATE,8)
    base.cyl(UP*1.45,.9,.26,DARK,8)
    light.cyl(UP*1.71,.76,.76,glow,8,.66)
    for i in 4:
        var a=TAU*i/4+PI/4
        var v=Vector3.RIGHT.rotated(UP,a)
        base.box(v*.76+UP*1.57,Vector3(.33,1.06,.39),paint,.066,a,.67)
    base.cyl(UP*2.49,.91,.23,FRAME,8,.81)
    base.cyl(UP*2.72,.8,.13,paint,8)
    base.cyl(UP*2.85,.62,.06,PLATE,8)
    gun.cyl(UP*2.91,.4,.34,DARK,8,.29)
    gun.box(UP*3.24,Vector3(1.24,.17,.31),paint,.043)
    gun.cyl(UP*3.42,.15,.37,FRAME,6,.087)
    gun.cyl(UP*3.79,.12,.16,glow,6)
    for s in [-1,1]:
        gun.box(Vector3(0,3.28,s*.23),Vector3(.8,.22,.13),FRAME,.04)

func receive(row):
    # Advance between consecutive snapshots even if multiple ticks occurred in one frame.
    last=goal
    goal=Vector3(row[4]*.01,0,row[5]*.01)
    aim=-row[6]*.001
    hp=int(row[7])
    moving=row[9]!=0
    if row[10]>0: recoil=.22

func animate(dt,alpha,selected):
    position=last.lerp(goal,clampf(alpha,0,1))
    if kind:
        chassis.rotation.y=lerp_angle(chassis.rotation.y,aim,minf(1,dt*15))
        selection.visible=selected
        shade.rotation.y=chassis.rotation.y
        turret.rotation.y=lerp_angle(turret.rotation.y,aim,minf(1,dt*24))
        turret.position=Vector3(-recoil,0,0).rotated(UP,turret.rotation.y)
    else:
        turret.rotation.y+=dt*1.25
    recoil=maxf(0,recoil-dt*1.25)
