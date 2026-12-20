extends Node3D
const Batch=preload("res://facets.gd")
const UP=Vector3.UP
var rng=RandomNumberGenerator.new()
var coast=PackedVector2Array()
var rocks=[]
var relay
var rotor
var crystal
var sea

var team_colors=[Color("ffba23"),Color("40deff"),Color("ff5946")]
var terrain=Batch.new()
var props=Batch.new()

func color_mat(col: Color, flat:=false):
    var m=StandardMaterial3D.new()
    m.albedo_color=col
    m.roughness=.95
    m.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED if flat else BaseMaterial3D.SHADING_MODE_PER_PIXEL
    return m

func bright():
    var m=StandardMaterial3D.new()
    m.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
    m.vertex_color_use_as_albedo=true
    m.vertex_color_is_srgb=true
    m.cull_mode=BaseMaterial3D.CULL_DISABLED
    return m

func set_up(layout):
    rng.seed=107
    var lighting=WorldEnvironment.new()
    var env=Environment.new()
    env.background_mode=Environment.BG_COLOR
    env.background_color=Color("167b91")
    env.ambient_light_source=Environment.AMBIENT_SOURCE_COLOR
    env.ambient_light_color=Color("cbe3ff")
    env.ambient_light_energy=.53
    lighting.environment=env
    add_child(lighting)
    var sun=DirectionalLight3D.new()
    sun.light_color=Color("fff0d5")
    sun.light_energy=.67
    sun.rotation_degrees=Vector3(-45,-39,0)
    sun.shadow_enabled=true
    sun.shadow_opacity=.76
    sun.directional_shadow_mode=DirectionalLight3D.SHADOW_ORTHOGONAL
    sun.directional_shadow_max_distance=107
    sun.shadow_bias=.015
    sun.shadow_normal_bias=.35
    add_child(sun)
    for point in layout.shore:
        coast.append(Vector2(point[0],point[1])*.01)
    for p in layout.rocks:
        rocks.append(Vector3(p[0],p[2],p[1])*.01)
    shore()
    landscape()
    platform(layout.rules.radius*.01)
    docks()
    terrain.build(self)
    props.build(self)

func shore():
    var m=ShaderMaterial.new()
    m.shader=preload("res://ocean.gdshader")
    sea=MeshInstance3D.new()
    sea.mesh=PlaneMesh.new()
    sea.mesh.size=Vector2(160,110)
    sea.position.y=-.84
    sea.material_override=m
    add_child(sea)
    var grass=Batch.new()
    var contour=[]
    var foam=Batch.new()
    for j in 8: contour.append(PackedVector3Array())
    for v in coast:
        var point=Vector3(v.x,0,v.y)
        var n=Vector3(v.x*.48,0,v.y).normalized()
        var tide=rng.randf_range(.36,1.25)
        contour[0].append(point+n*(tide+1.33)-UP*.805)
        contour[1].append(point+n*(tide+1.2)-UP*.80)
        contour[2].append(point+n*(tide+.8)-UP*.79)
        contour[3].append(point+n*(tide+.54)-UP*.78)
        contour[4].append(point+n*tide-UP*.36)
        contour[5].append(point+n*.05-UP*.29)
        contour[6].append(point-n*.1-UP*.09)
        contour[7].append(point-n*.4)
    foam.strip(contour[0],contour[1],Color("86eee1"),.04)
    foam.strip(contour[1],contour[2],Color("59d9c8"),.06)
    foam.strip(contour[2],contour[3],Color("c7f9df"),.05)
    foam.build(self,bright(),false)
    terrain.strip(contour[3],contour[4],Color("fae4ad"),.07)
    terrain.strip(contour[4],contour[5],Color("fedc95"),.04)
    terrain.strip(contour[5],contour[6],Color("aa743c"),.19)
    terrain.strip(contour[6],contour[7],Color("b7c254"),.11)
    grass.cap(Vector3.ZERO,contour[7],Color.WHITE)
    m=ShaderMaterial.new()
    m.shader=preload("res://meadow.gdshader")
    grass.build(self,m,false)

func pebble(p: Vector3,r: float,col: Color,h:=.7):
    var base=props.circle(p,r,6,rng.randf())
    var upper=PackedVector3Array()
    for v in base:
        upper.append(p+(v-p)*rng.randf_range(.53,.92)+UP*r*h*rng.randf_range(.72,1.1))
    props.strip(base,upper,col,.22)
    props.cap(p+UP*r*h*1.19,upper,col.lightened(.09))

func palm(p: Vector3,s: float):
    var top=p
    var bend=Vector3(.095,0,0).rotated(UP,rng.randf_range(0,TAU))*s
    for i in 6:
        var prev=top
        top+=UP*.365*s+bend*(1.0-i*.09)
        var a=props.circle(prev,(.14-.01*i)*s,6)
        var b=props.circle(top,(.12-.01*i)*s,6)
        props.strip(a,b,Color("8d623d") if i%2 else Color("b7854e"),.13)
    for leaf in 10:
        var a=TAU*leaf/10+rng.randf_range(-.14,.14)
        var d=Vector3(cos(a),0,sin(a))*s*rng.randf_range(.87,1.2)
        var w=d.cross(UP)*.235
        var col=[Color("2c9860"),Color("80bf3d"),Color("53b64b"),Color("2a874b"),Color("9ccc4e")][rng.randi_range(0,4)]
        var peak=top+d*.63+UP*(.45 if leaf%2 else .1)*s
        var end=top+d*(1.22 if leaf%2 else 1.38)-UP*(.04 if leaf%2 else .72)*s
        for side in [-1,1]:
            var edge=peak+w*side-UP*.15*s
            props.tri(top,peak,edge,col,true)
            props.tri(peak,edge,end,col.darkened(.12),true)
    props.cyl(top,.12*s,.31*s,Color("96c93c"),5,.01)

func clump(pos: Vector3, size: float):
    for i in 6:
        var a=rng.randf()*TAU
        var d=Vector3(cos(a),0,sin(a))*size
        var side=d.cross(UP)*.14
        var tip=pos+d*.57+UP*rng.randf_range(.42,1.06)*size
        props.tri(pos-side,pos+side,tip,[Color("59913b"),Color("c1d447"),Color("89b83f")][i%3],true)

func landscape():
    for r in rocks:
        var c=Vector3(r.x,0,r.z)
        terrain.cyl(c,r.y*1.36,.018,Color("a4a754"),10)
        for i in 9:
            var a=TAU*i/9
            var p=c+Vector3(cos(a),0,sin(a))*r.y*.79
            pebble(p,r.y*rng.randf_range(.27,.5),Color("687178"),1.5)
            clump(p*1.03,.61)
        pebble(c,r.y*.94,Color("677788"),1.31)
        pebble(c+Vector3(.46,.3,.27),r.y*.53,Color("899399"),1.6)
        palm(c+Vector3(-.91,0,-.96),1.16)
        palm(c+Vector3(.75,0,-.84),.87)
        for i in 8:
            var d=Vector3.RIGHT.rotated(UP,rng.randf()*TAU)
            clump(c+d*(r.y+rng.randf_range(.1,.6)),rng.randf_range(.4,.9))
    for i in coast.size():
        var v=coast[i]
        var p=Vector3(v.x,0,v.y)
        var n=Vector3(v.x*.48,0,v.y).normalized()
        if abs(p.x)>21 and abs(p.z)<3: continue
        var plant=p-n*1.17
        if i%4==1 or i in [2,10,20,30,34,44,49,52,60]:
            if abs(plant.x)>3.6 or abs(plant.z)>9.5: palm(plant,rng.randf_range(.62,1.28))
        if i%3!=0: pebble(p-n*.66-UP*.025,rng.randf_range(.27,.94),Color("859294"),1)
        for j in 3:
            clump(p-n*rng.randf_range(.54,1.63)+Vector3.RIGHT*rng.randf_range(-.56,.56),rng.randf_range(.28,.77))
        for j in (2 if i%3==0 else 0):
            var r=rng.randf_range(.24,.73)
            pebble(p+n*rng.randf_range(1.68,3.72)-UP*.95,r,Color("72838a"),1.23)
    for j in 430:
        var v=Vector2(rng.randf_range(-20,20),rng.randf_range(-8.7,8.7))
        var p=Vector3(v.x,.014,v.y)
        if not Geometry2D.is_point_in_polygon(v,coast) or v.length()<3.6: continue
        if abs(p.z)<1.15 or abs(abs(p.z)-6*cos(.105*p.x))<.68 or abs(p.x)>14:
            terrain.box(p,Vector3(rng.randf_range(.05,.32),.012,.086),Color("d1ac64") if j%2 else Color("ffe298"),.025,j)
        elif j%4:
            clump(p,rng.randf_range(.12,.37))
        else:
            pebble(p,rng.randf_range(.07,.18),Color("b4b391"),.48)

func platform(radius):
    var c=Vector3.ZERO
    terrain.cyl(c,2.27,.075,Color("374855"),12)
    terrain.cyl(UP*.075,2.13,.034,Color("93988a"),12)
    terrain.cyl(UP*.11,1.8,.026,Color("546776"),12)
    terrain.cyl(UP*.14,1.39,.036,Color("233646"),12)
    for i in 12:
        var v=Vector3.RIGHT.rotated(UP,TAU*i/12)
        props.box(v*1.98+UP*.11,Vector3(.33,.076,.87),Color("e6dfbc"),.036,TAU*i/12)
        if i%3==0:
            props.box(v*1.16+UP*.12,Vector3(.35,.49,.42),Color("303c4e"),.06,TAU*i/12)
    var bits=Batch.new()
    bits.ring(UP*.056,radius,.108,Color.WHITE,120,6)
    bits.ring(UP*.14,1.7,.074,Color.WHITE,60,5)
    bits.ring(UP*.23,1.03,.097,Color.WHITE,48)
    relay=bits.build(self,color_mat(team_colors[0],true),false)
    var gem=Batch.new()
    var band=gem.circle(Vector3.ZERO,.53,5)
    for i in 5:
        gem.tri(UP*.89,band[i],band[(i+1)%5],Color.WHITE,true)
        gem.tri(-UP*.83,band[(i+1)%5],band[i],Color.WHITE)
    crystal=gem.build(self,color_mat(Color("ffb426")))
    var cage=Batch.new()
    for i in 3:
        var v=Vector3.RIGHT.rotated(UP,TAU*i/3)
        cage.box(v*.8,Vector3(.17,1.08,.25),Color("213548"),.03,TAU*i/3,.77)
        cage.box(v*.8+UP*1.09,Vector3(.17,.19,.23),Color("ffcf56"),.018,TAU*i/3)
    rotor=cage.build(self)
    rotor.position.y=.18

func docks():
    for side in [-1,1]:
        for i in 9:
            props.box(Vector3(side*(20.45+i*.7),-.16,0),Vector3(.65,.18,2.58),Color("997351") if i%2 else Color("be9059"),.05)
            if i%3==2:
                for j in [-1,1]:
                    var p=Vector3(side*(20.45+i*.7),-.9,1.17*j)
                    props.cyl(p,.15,1.11,Color("4e5152"),8)
                    props.cyl(p+UP*1.11,.17,.11,Color("e4ca86"),8)
        for i in 3:
            var p=Vector3(side*(20.5+i*.65),.02,.53*side)
            props.box(p,Vector3(.62,.53,.64),Color("575959"),.04)
            props.box(p+UP*.38,Vector3(.645,.088,.66),Color("e5b456"))
        for i in 5:
            var p=Vector3(side*(18-i*.9),0,-3.3*side)
            props.box(p,Vector3(.82,.45,.5),Color("73807c"),.065,0,.83)
            props.box(p+UP*.45,Vector3(.56,.04,.32),Color("c7c7af"))
        for i in 6:
            var p=Vector3(side*(6.2+1.41*i),.026,-1.32*side)
            terrain.box(p,Vector3(.55,.032,.104),Color("f8e5ad"),.01)
        for i in [0,1]:
            var p=Vector3(side*(12.8-4.27*i),0,-3.33*side)
            props.cyl(p,.2,1.3,Color("384650"),6,.096)
            props.cyl(p+UP*1.3,.145,.16,Color("ffdb75"),6)

func animate(time: float, owner: int):
    crystal.rotation.y=time*.9
    crystal.position.y=1.76+.14*sin(time*2.7)
    rotor.rotation.y=-time*.55
    relay.material_override.albedo_color=team_colors[owner]
    crystal.material_override.albedo_color=team_colors[owner]
