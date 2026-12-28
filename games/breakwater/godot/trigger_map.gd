extends Control
## Same zero-based tile coordinates and orientation as the World Editor.
const Map=preload("res://map_data.gd")
signal picked(cell)
var doc
var term
var hover=-1

func setup(d,t):
    doc=d
    term=t
    clip_contents=true
    mouse_default_cursor_shape=CURSOR_CROSS
    mouse_exited.connect(func():
        hover=-1
        queue_redraw())

func _gui_input(e):
    if not (e is InputEventMouseMotion or e is InputEventMouseButton): return
    var p=Vector2i((e.position*Vector2(Map.W,Map.H)/size).floor())
    if not Map.inside(p): return
    hover=p.y*Map.W+p.x
    if (e is InputEventMouseButton and e.pressed and e.button_index==MOUSE_BUTTON_LEFT) or (e is InputEventMouseMotion and e.button_mask&MOUSE_BUTTON_MASK_LEFT):
        picked.emit(hover)
        accept_event()
    queue_redraw()

func _draw():
    if not doc: return
    var step=size.x/Map.W
    for y in Map.H:
        for x in Map.W:
            var tile=doc.tiles[y][x]
            var fill=Color(Map.COLORS[tile]).darkened(.32 if (x+y)%2 else .36)
            draw_rect(Rect2(x*step,y*step,step,step),fill)
            if doc.props[y][x]: draw_circle((Vector2(x,y)+Vector2(.5,.5))*step,2,fill.lightened(.24))
    for unit in doc.units:
        var p=(Vector2(Map.pos(unit))+Vector2(.5,.5))*step
        var tone=[Color("ffda80"),Color("62d3ff"),Color("ff7866")][unit[1]]
        if unit[0]==4: draw_arc(p,15,0,TAU,40,tone,1.6,true)
        if unit[0]==0:
            draw_rect(Rect2(p-Vector2(8,8),Vector2(16,16)),Color("061521"))
            draw_rect(Rect2(p-Vector2(6,6),Vector2(12,12)),tone)
        else:
            draw_circle(p,5,Color("061521"))
            draw_circle(p,3.5,tone)
    if hover>=0:
        draw_rect(Rect2(Vector2(hover%44,hover/44)*step,Vector2.ONE*step),Color.WHITE,false,1)
    var target=(Vector2(term.cell%44,term.cell/44)+Vector2(.5,.5))*step
    if term.has("radius"):
        draw_circle(target,step*term.radius,Color("ffda802c"))
        draw_arc(target,step*term.radius,0,TAU,80,Color("ffda80"),2,true)
    for i in 4:
        var dir=Vector2.from_angle(i*PI/2)
        draw_line(target+dir*6,target+dir*15,Color("061521"),5)
        draw_line(target+dir*6,target+dir*14,Color.WHITE,2)
    draw_circle(target,7,Color("061521"))
    draw_arc(target,6,0,TAU,30,Color.WHITE,2,true)
    draw_circle(target,3,Color("ffca62"))
