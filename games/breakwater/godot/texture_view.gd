extends Control
## Magnify the actual UV0 coordinates used by surfaces bound to a DDS reference.
const Tools=preload("res://model_tools.gd")
const SHADER=preload("res://texture_inspector.gdshader")
const LIMIT=40000
var image=TextureRect.new()
var wires=Control.new()
var texture
var edges=PackedVector2Array()
var used=Rect2()
var origin=Vector2.ZERO
var zoom=1.
var overlay=true
var complete=true
var drag=false
var reference

func _ready():
    clip_contents=true
    mouse_filter=MOUSE_FILTER_IGNORE
    image.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
    image.texture_filter=TEXTURE_FILTER_NEAREST
    image.material=ShaderMaterial.new()
    image.material.shader=SHADER
    image.mouse_filter=MOUSE_FILTER_IGNORE
    add_child(image)
    wires.mouse_filter=MOUSE_FILTER_IGNORE
    add_child(wires)
    wires.draw.connect(draw_uv)

func inspect(model,key,mask):
    show()
    image.material.set_shader_parameter("alpha_channel",mask)
    if reference==model and texture==model.images[key]: return
    reference=model
    texture=model.images[key]
    image.texture=texture
    edges.clear()
    complete=true
    drag=false
    var seen={}
    var first=true
    used=Rect2()
    var mesh=model.mesh
    for surface in mesh.get_surface_count():
        var material=mesh.surface_get_material(surface)
        if not Tools.MAPS.keys().any(func(k): return material.get_shader_parameter(k)==texture): continue
        var data=mesh.surface_get_arrays(surface)
        var uv=data[Mesh.ARRAY_TEX_UV]
        var idx=data[Mesh.ARRAY_INDEX]
        for vertex in idx:
            var pt=uv[vertex]
            if first: used=Rect2(pt,Vector2.ZERO)
            first=false
            used=used.expand(pt)
        if not complete: continue
        for i in range(0,idx.size(),3):
            if edges.size()>=LIMIT*2:
                complete=false
                break
            for j in 3:
                if edges.size()>=LIMIT*2: break
                var a=uv[idx[i+j]]
                var b=uv[idx[i+(j+1)%3]]
                var pair=Vector4(a.x,a.y,b.x,b.y) if a<b else Vector4(b.x,b.y,a.x,a.y)
                if not seen.has(pair):
                    edges.append(a)
                    edges.append(b)
                    seen[pair]=true
    fit(false)

func release():
    hide()
    drag=false
    reference=null
    texture=null
    image.texture=null
    edges.clear()

func fit(tight):
    var region=used if tight else Rect2(0,0,1,1)
    var box=texture.get_size()*region.size
    var base=minf((size.x-28)/texture.get_width(),(size.y-28)/texture.get_height())
    zoom=clampf(minf((size.x-28)/maxf(1.,box.x),(size.y-28)/maxf(1.,box.y))/base,1.,64.)
    image.size=texture.get_size()*zoom*base
    origin=size*.5-image.size*region.get_center()
    update_pan()

func magnify(anchor,step):
    var factor=clampf(zoom*step,1.,64.)/zoom
    zoom*=factor
    image.size*=factor
    origin=anchor+(origin-anchor)*factor
    update_pan()

func update_pan():
    origin=origin.clamp(Vector2(18,18)-image.size,size-Vector2(18,18))
    image.position=origin
    wires.queue_redraw()

func draw_uv():
    if not overlay or not edges: return
    var points=PackedVector2Array()
    points.resize(edges.size())
    for i in edges.size(): points[i]=origin+edges[i]*image.size
    wires.draw_multiline(points,Color("5effdaab"),1.)
    # Palette meshes often collapse all three corners to the very same texel.
    if edges.size()<1024:
        for i in range(0,edges.size(),2):
            if edges[i]==edges[i+1]: wires.draw_circle(points[i],3.,Color("ffcb79"),false,1.5,true)
