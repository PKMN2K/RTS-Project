extends RefCounted
## Solid flat-shaded meshes. Batch each rigid part in a single draw, including the landscape.
var vertices := PackedVector3Array()
var normals := PackedVector3Array()
var colors := PackedColorArray()

func tri(a: Vector3, b: Vector3, c: Vector3, color: Color, up:=false):
    var n := (c-a).cross(b-a).normalized()
    if up and n.y < 0:
        var temp := b
        b = c
        c = temp
        n = -n
    vertices.append(a)
    vertices.append(b)
    vertices.append(c)
    for k in 3:
        normals.append(n)
        colors.append(color)

func quad(a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color, up:=false):
    tri(a,b,c,col,up)
    tri(a,c,d,col,up)

func circle(p: Vector3, r: float, sides: int, start:=0.0) -> PackedVector3Array:
    var ring := PackedVector3Array()
    for i in sides:
        var a := TAU*i/sides + start
        ring.append(p + r*Vector3(cos(a),0,sin(a)))
    return ring

func strip(a, b, color: Color, facets:=0.0):
    for i in a.size():
        var j = (i+1) % a.size()
        var c := color.darkened(facets*(0.5+0.5*sin(i*5.77)))
        quad(a[i],a[j],b[j],b[i],c)

func cap(p: Vector3, points, col: Color):
    for i in points.size():
        tri(p,points[i],points[(i+1)%points.size()],col,true)

func cyl(p: Vector3, r: float, h: float, color: Color, segments:=12, top:=-1.0, rot:=0.0):
    var a := circle(p,r,segments,rot)
    var b := circle(p+Vector3.UP*h,r if top<0 else top,segments,rot)
    strip(a,b,color)
    cap(p+Vector3.UP*h,b,color)

func ring(p: Vector3, radius: float, thick: float, color: Color, n:=40, gap:=0):
    var outer := circle(p,radius,n)
    var inner := circle(p,radius-thick,n)
    for i in n:
        if gap and i%gap == 0: continue
        var j := (i+1)%n
        quad(outer[i],outer[j],inner[j],inner[i],color,true)

# Chamfered armor panels and boxes. The pivot is centered on the lower surface.
func box(p: Vector3, size: Vector3, color: Color, bevel:=0.0, yaw:=0.0, taper:=1.0):
    var x := size.x*.5
    var z := size.z*.5
    var k := minf(bevel,minf(x,z)*.9)
    var points = [Vector2(x,-z+k),Vector2(x,z-k),Vector2(x-k,z),Vector2(-x+k,z),Vector2(-x,z-k),
        Vector2(-x,-z+k),Vector2(-x+k,-z),Vector2(x-k,-z)] if k>0 else [Vector2(x,-z),Vector2(x,z),Vector2(-x,z),Vector2(-x,-z)]
    var bottom := PackedVector3Array()
    var roof := PackedVector3Array()
    var top := p+Vector3.UP*size.y
    for pt in points:
        var v := Vector3(pt.x,0,pt.y).rotated(Vector3.UP,yaw)
        bottom.append(p+v)
        roof.append(top+v*taper)
    strip(bottom,roof,color)
    cap(top,roof,color)

func build(parent: Node3D, mat: Material=null, casts:=true) -> MeshInstance3D:
    var m := MeshInstance3D.new()
    var arr := []
    arr.resize(Mesh.ARRAY_MAX)
    arr[Mesh.ARRAY_VERTEX]=vertices
    arr[Mesh.ARRAY_NORMAL]=normals
    arr[Mesh.ARRAY_COLOR]=colors
    var batch := ArrayMesh.new()
    batch.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arr)
    if mat == null:
        mat = StandardMaterial3D.new()
        mat.vertex_color_use_as_albedo=true
        mat.vertex_color_is_srgb=true
        mat.roughness=.87
        mat.specular_mode=BaseMaterial3D.SPECULAR_DISABLED
        mat.cull_mode=BaseMaterial3D.CULL_DISABLED
    m.mesh=batch
    m.material_override=mat
    if not casts: m.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
    parent.add_child(m)
    return m
