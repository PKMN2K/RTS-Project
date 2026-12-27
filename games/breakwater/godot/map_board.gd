extends "res://island.gd"
## The game and editor build the same landscape. Only dirty chunks and their coast edges are rebuilt.
const Map=preload("res://map_data.gd")
const Island=preload("res://island.gd")
const CHUNK=6
const DIRS=[Vector2i(0,1),Vector2i(1,0),Vector2i(0,-1),Vector2i(-1,0)]
var chunks={}
var beacon
var radar=Image.create(Map.W,Map.H,false,Image.FORMAT_RGB8)
var minimap:ImageTexture

func _ready():
    var ocean=ShaderMaterial.new()
    ocean.shader=preload("res://ocean.gdshader")
    sea=MeshInstance3D.new()
    sea.mesh=PlaneMesh.new()
    sea.mesh.size=Vector2(160,110)
    sea.position.y=-.84
    sea.material_override=ocean
    add_child(sea)
    beacon=Island.new()
    add_child(beacon)
    beacon.platform(3.6)
    beacon.terrain.build(beacon)
    beacon.props.build(beacon)
    minimap=ImageTexture.create_from_image(radar)

func animate(t:float,owner:int):
    beacon.animate(t,owner)

func tile_at(d,p):
    if not Map.inside(p): return 0
    return d.tiles[p.y][p.x]

func ledge(p,dir,height):
    var normal=Vector3(dir.x,0,dir.y)
    var tangent=normal.cross(UP)
    var edge=p+normal*.5
    var a=edge-tangent*.5
    var b=edge+tangent*.5
    terrain.quad(a+UP*height,b+UP*height,b-UP*.18,a-UP*.18,Color("8c965f") if height==0 else Color("51677e"))
    terrain.quad(a-UP*.18,b-UP*.18,b-UP*.79,a-UP*.79,Color("caaa71"))
    for j in 2:
        var u=normal*(.12 if j==0 else .26)
        var v=normal*(.26 if j==0 else .42)
        var pos_a=a-UP*(.77+.02*j)
        var pos_b=b-UP*(.77+.02*j)
        terrain.quad(pos_a+u-normal*.12,pos_b+u-normal*.12,pos_b+v,pos_a+v,Color("fae7aa") if not j else Color("93e4d8"),true)

func scenery(p,id):
    match id:
        1: palm(p,rng.randf_range(.76,1.02))
        2:
            for j in 3:
                var c=p+Vector3(-.24+.24*j,0,.16 if j%2 else -.12)
                var h=rng.randf_range(.57,1.32)
                props.cyl(c,.22,h,Color("7582bf"),5,.135)
                props.cyl(c+UP*h,.135,.26,Color("cddcff"),5,.003)
        3:
            props.box(p,Vector3(.77,.64,.77),Color("384f61"),.06)
            props.box(p+UP*.22,Vector3(.79,.11,.79),Color("f4ab3c"),.03)
            props.box(p+UP*.64,Vector3(.65,.048,.65),Color("8b9da7"),.04)
        4:
            props.cyl(p,.27,.23,Color("526573"),8)
            props.cyl(p,.13,1.24,Color("304654"),8,.095)
            props.cyl(p+UP*1.24,.15,.31,Color("ffe59d"),8)
            props.cyl(p+UP*1.55,.15,.08,Color("3c5362"),8)

func draw_tile(d,cell):
    var t=tile_at(d,cell)
    radar.set_pixel(cell.x,cell.y,Color(Map.COLORS[t]))
    if t==0: return
    var p=Map.point(cell)
    var c=Color(Map.COLORS[t]).darkened(rng.randf_range(.0,.065))
    var rise=.71 if t==4 else 0.
    var half=Vector3(.5,0,.5)
    var cross=Vector3(.5,0,-.5)
    var top=p+UP*rise
    terrain.quad(top-half,top+cross,top+half,top-cross,c,true)
    var across=tile_at(d,cell+Vector2i.RIGHT)==5 or tile_at(d,cell+Vector2i.LEFT)==5
    for n in DIRS:
        var other=tile_at(d,cell+n)
        var normal=Vector3(n.x,0,n.y)
        var yaw=0. if n.y else PI*.5
        if not other: ledge(p,n,rise)
        elif t==4 and other!=4:
            var a=p+normal*.5
            var w=normal.cross(UP)*.5
            terrain.quad(a-w,a+w,a+w+UP*rise,a-w+UP*rise,Color("566574"))
        if t==3 and other!=3 and other!=5:
            terrain.box(p+normal*.448,Vector3(.81,.029,.044),Color("e7ca82"),0,yaw)
        if t==5 and ((across and n.y!=0) or (not across and n.x!=0)) and other!=5:
            props.box(p+normal*.45,Vector3(.99,.15,.084),Color("674735"),0,yaw)
            props.cyl(p+normal*.45,.088,.33,Color("815c44"),6)
            props.cyl(p+normal*.45+UP*.33,.092,.035,Color("f8d68d"),6)
    match t:
        1,2:
            var off=Vector3(rng.randf_range(-.35,.35),.007,rng.randf_range(-.35,.35))
            if t==1 and rng.randf()<.22: clump(p+off,rng.randf_range(.12,.27))
            else:
                var u=p+off
                terrain.tri(u-cross*.15,u+half*.31,u+cross*.43,c.lightened(.15),true)
        3:
            terrain.box(p+UP*.005,Vector3(.95,.016,.95),Color("7b9299").darkened(rng.randf()*.08),.068)
        4:
            pebble(top-UP*.28,.72,Color("627387"),1.42)
            pebble(top+cross*.44,.31,Color("8c98a0"),1.15)
        5:
            for i in 4:
                var axis=Vector3.RIGHT if across else Vector3.BACK
                terrain.box(p+axis*(.25*i-.375),Vector3(.227,.052,.988),Color("dda665") if i%2 else Color("c79252"),.013,0 if across else PI*.5)
    scenery(top,d.props[cell.y][cell.x])

func repaint(d,area=Rect2i(0,0,Map.W,Map.H)):
    beacon.position=Map.relay(d)
    var dirty=area.grow(1)
    for y in range(0,Map.H,CHUNK):
        for x in range(0,Map.W,CHUNK):
            var origin=Vector2i(x,y)
            if not dirty.intersects(Rect2i(x,y,CHUNK,CHUNK)): continue
            if chunks.has(origin): chunks[origin].free()
            var part=Node3D.new()
            chunks[origin]=part
            add_child(part)
            terrain=Batch.new()
            props=Batch.new()
            for j in range(y,mini(Map.H,y+CHUNK)):
                for i in range(x,mini(Map.W,x+CHUNK)):
                    rng.seed=437+i*173+j*559
                    draw_tile(d,Vector2i(i,j))
            if terrain.vertices.size(): terrain.build(part)
            if props.vertices.size(): props.build(part)
    minimap.update(radar)
