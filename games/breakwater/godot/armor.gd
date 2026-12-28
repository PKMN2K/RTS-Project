extends Node3D
## Positive X is forward. Pose, selection and camera rendering do not affect collision or simulation.
const Batch=preload("res://facets.gd")
const UP=Vector3.UP
var uid:int
var serial:int
var team:int
var kind:int
var spec={}
var structure=false
var hp:int
var max_hp:int
var moving=false
var airborne=false
var hover_clock=0.
var aim:float
var last:Vector3
var goal:Vector3
var chassis=Node3D.new()
var selection
var shade
var actor
var fire_time=0.
var energy=0
var shield=0
var frozen=0
var boosted=0
var cooldown=[0,0,0]

func set_up(row,catalog,definition={}):
    spec=definition
    structure=not definition.speed if definition else not row[3]
    uid=int(row[0])
    serial=int(row[1])
    team=int(row[2])
    kind=int(row[3])
    max_hp=int(row[8])
    hp=int(row[7])
    goal=Vector3(row[4],row[11],row[5])*.01
    airborne=goal.y>0
    hover_clock=uid*.83
    position=goal
    last=goal
    aim=-row[6]*.001
    var dark=Batch.new()
    if not structure:
        var glass=StandardMaterial3D.new()
        glass.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        glass.vertex_color_use_as_albedo=true
        glass.vertex_color_is_srgb=true
        glass.cull_mode=BaseMaterial3D.CULL_DISABLED
        var highlight=Batch.new()
        var r=1.37 if airborne else 1.12 if spec.get("base",kind)==2 else .97
        highlight.ring(UP*.094,r,.11,Color("122f41"),40)
        highlight.ring(UP*.101,r-.02,.067,Color("87faff"),40)
        selection=highlight.build(self,glass,false)
        selection.visible=false
        if airborne:
            var outline=PackedVector3Array()
            for point in [Vector2(1.18,0),Vector2(-.78,1),Vector2(-.52,.38),Vector2(-.93,.3),
                    Vector2(-.93,-.3),Vector2(-.52,-.38),Vector2(-.78,-1)]:
                outline.append(Vector3(point.x,.064,point.y))
            dark.cap(UP*.064,outline,Color.WHITE)
        else:
            dark.cyl(UP*.057,r*.87,.006,Color("504530"),14)
    else:
        dark.cyl(UP*.026,1.38 if spec.get("footprint",2)==1 else 2.48,.018,Color("514531"),12)
    var sm=StandardMaterial3D.new()
    sm.transparency=BaseMaterial3D.TRANSPARENCY_ALPHA
    sm.albedo_color=Color("12203080")
    sm.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    shade=dark.build(self,sm,false)
    shade.position.y=-goal.y
    if kind==1: shade.scale.z=.81
    add_child(chassis)
    if not structure: chassis.rotation.y=aim
    dress(catalog)

func dress(catalog):
    if actor:
        chassis.remove_child(actor)
        actor.queue_free()
    actor=(catalog.appearance(spec) if spec else catalog.active[kind]).instantiate(team)
    chassis.add_child(actor)
    catalog.fit(actor,kind,spec)
    actor.play(actor.action_clip("Stand"))
    fire_time=0.

func receive(row,cast=false):
    energy=int(row[12])
    shield=int(row[13])
    frozen=int(row[14])
    boosted=int(row[15])
    for i in 3: cooldown[i]=int(row[i+17])
    if not cast: last=goal
    goal=Vector3(row[4],row[11],row[5])*.01
    aim=-row[6]*.001
    hp=int(row[7])
    moving=row[9]!=0
    if row[10]>0:
        var attack=actor.action_clip("Attack Walk" if moving else "Attack")
        if attack:
            actor.play(attack,true)
            fire_time=minf(.65,actor.player.current_animation_length)

func animate(dt,alpha,selected):
    position=last.lerp(goal,clampf(alpha,0,1))
    if not structure:
        if airborne:
            hover_clock+=dt*2.9
            var turn=angle_difference(chassis.rotation.y,aim)
            var lean=clampf(-turn*.64,-.41,.41) if moving else 0.
            chassis.rotation.x=lerpf(chassis.rotation.x,lean,1.-exp(-dt*7.))
            chassis.position.y=sin(hover_clock)*.078
            chassis.rotation.y=lerp_angle(chassis.rotation.y,aim,1.-exp(-dt*10.))
        else:
            chassis.rotation.y=lerp_angle(chassis.rotation.y,aim,minf(1,dt*15))
        selection.visible=selected
        shade.rotation.y=chassis.rotation.y
    fire_time-=dt
    if fire_time<=0 and not frozen:
        actor.play(actor.action_clip("Walk" if moving else "Stand"),not actor.player.is_playing())
    if not frozen: actor.advance(dt)
