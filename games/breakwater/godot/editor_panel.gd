extends RefCounted
## All hit regions and brush feedback use the same logical canvas as the match.
const Map=preload("res://map_data.gd")
const Obj=Map.Obj
const Ink=Color("081924")
const Dim=Color("a4bbc9")
const Text=Color("f0f8fa")
const Line=Color("345464")
const Bright=Color("62f0db")
const Amber=Color("ffcb79")
const Red=Color("ff897b")
const TILES=["Water","Grass","Sand","Road","Cliff","Bridge"]
const PROPS=["Eraser","Palm","Crystal","Cargo","Lamp"]
var h
var ed
var hint=""

func label(t,x,y,size=16,color=Text,align=0,bold=true):
    h.label(t,Vector2(x,y),size,color,bold,align)

func button(id,txt,x,y,w,height=40,on=false,tip="",enabled=true,primary=false):
    var r=Rect2(x,y,w,height)
    if enabled: h.boxes[id]=r
    var over=r.has_point(ed.mouse) and enabled
    if over and tip: hint=tip
    var bg=Color("153344") if enabled else Color("112837")
    if on: bg=Color("14505a")
    if over: bg=Color("235262")
    if primary: bg=Color("8efbe4") if over else Bright
    h.box(r,bg,7,Bright if on or over else Line)
    if txt:
        label(txt,x+w*.5,y+height*.5+6,16,Ink if primary else Bright if on else Text if enabled else Color("5f7e8e"),.5)
    return over

func toggle(id,txt,y,on,tip):
    button(id,"",1059,y,272,41,on,tip)
    label(txt,1073,y+27,16,Bright if on else Text)
    h.box(Rect2(1280,y+10,37,21),Bright if on else Color("365566"),11)
    h.draw_circle(Vector2(1306 if on else 1291,y+20.5),7,Ink if on else Dim)

# Small terrain swatches show the surface and the thickness of the tile.
func swatch(p,k):
    var c=Color(Map.COLORS[k])
    var a=p+Vector2(-22,-4)
    var b=p+Vector2(0,-15)
    var v=p+Vector2(22,-4)
    var z=p+Vector2(0,7)
    var depth=Vector2(0,9)
    h.poly([a,z,z+depth,a+depth],c.darkened(.28))
    h.poly([z,v,v+depth,z+depth],c.darkened(.48))
    h.poly([a,b,v,z],c)
    match k:
        0:
            h.line(p+Vector2(-10,-2),p+Vector2(1,-7),Color("c4fff3"),2.)
            h.line(p+Vector2(1,-1),p+Vector2(10,-5),Color("67ddd6"),2.)
        1:
            for x in [-8.,6.]:
                var base=p+Vector2(x,-3)
                for dx in [-4,1,5]: h.line(base,base+Vector2(dx,-6-absf(dx-2)*.4),Color("d6f994") if dx>0 else Color("467336"),2.)
        2:
            for dx in [-9,4,8]: h.draw_circle(p+Vector2(dx,-4+dx%3),1.7,Color("c39654"))
        3:
            for x in [-8.,4.]:
                h.line(p+Vector2(x,-4-.5*x),p+Vector2(x+6,-7-.5*x),Amber,2)
        4:
            h.poly([p+Vector2(-15,-3),p+Vector2(-9,-13),p+Vector2(2,-18),p+Vector2(15,-6),p+Vector2(2,1)],Color("8998ae"))
            h.poly([p+Vector2(2,-18),p+Vector2(15,-6),p+Vector2(2,1)],Color("627389"))
            h.poly([p+Vector2(-9,-13),p+Vector2(2,-18),p+Vector2(9,-12),p+Vector2(0,-8)],Color("b7c9d1"))
        5:
            for i in [1,2,3]:
                var t=i*.25
                h.line(a.lerp(b,t),z.lerp(v,t),Color("724f37"),2)
            h.line(a,b,Amber,2)
            h.line(z,v,Amber,2)

func icon(p,k):
    if k==0:
        h.poly([p+Vector2(-12,3),p+Vector2(1,-11),p+Vector2(13,-1),p+Vector2(0,12)],Red)
        h.line(p+Vector2(-13,13),p+Vector2(16,13),Dim,2)
    if k==1:
        h.line(p+Vector2(3,15),p+Vector2(-1,-5),Color("ce9357"),5)
        for a in 6:
            var v=Vector2.from_angle(a*TAU/6)
            var center=p-Vector2(0,5)
            h.poly([center,center+v*9+v.orthogonal()*6,center+v*18+Vector2(0,3),center+v*9-v.orthogonal()*3],Color("94cf5d") if a%2 else Color("65bb7f"))
    if k==2:
        for i in [-1,1,0]: h.diamond(p+Vector2(11*i,abs(i)*4),10 if i else 16,Color("849ceb") if i else Color("d2dfff"))
    if k==3:
        h.box(Rect2(p.x-13,p.y-12,26,26),Color("627581"),3,Dim)
        h.line(p-Vector2(13,0),p+Vector2(13,0),Amber,5)
    if k==4:
        h.line(p+Vector2(0,15),p+Vector2(0,-7),Dim,4)
        h.draw_circle(p+Vector2(0,-9),12,Color("fbcf6460"))
        h.draw_circle(p+Vector2(0,-9),7,Color("ffdc87"))

func cell_rect(p,r=0):
    var center=ed.game.screen(Map.point(p))
    var size=Vector2(1.,.8603)*(1366./ed.zoom)*(1+2*r)
    return Rect2(center-size*.5,size)

func overlay():
    var start=cell_rect(Vector2i.ZERO).position
    var size=cell_rect(Vector2i.ZERO).size
    if ed.paths:
        for y in Map.H:
            for x in Map.W:
                if Map.blocked(ed.doc.tiles[y][x]):
                    h.draw_rect(Rect2(start+Vector2(x,y)*size,size),Color("db52636c"))
    if ed.grid:
        for i in Map.W+1:
            var a=start+Vector2(i*size.x,0)
            h.draw_line(a,a+Vector2(0,Map.H*size.y),Color("14313e73"),1)
        for j in Map.H+1:
            var a=start+Vector2(0,j*size.y)
            h.draw_line(a,a+Vector2(Map.W*size.x,0),Color("14313e73"),1)
    if ed.tab=="units":
        for u in ed.doc.units:
            var pt=cell_rect(Map.pos(u)).get_center()
            var color=h.TEAM[u[1]]
            if Obj.air(ed.doc,u[0]): h.draw_dashed_line(pt,ed.game.screen(Map.point(Map.pos(u))+Vector3.UP*Obj.height(ed.doc,u[0])),color,2,4)
            h.draw_arc(pt,Obj.radius(ed.doc,u[0])*size.x,0,TAU,36,color,1.7,true)
    if ed.problem:
        for u in ed.doc.units:
            if Obj.air(ed.doc,u[0]): continue
            var p=Map.pos(u)
            var r=Obj.footprint(ed.doc,u[0])
            for y in range(p.y-r,p.y+r+1):
                for x in range(p.x-r,p.x+r+1):
                    if not Map.inside(Vector2i(x,y)) or Map.blocked(ed.doc.tiles[y][x]):
                        h.draw_rect(cell_rect(Vector2i(x,y)),Red,false,2.5)
    if ed.moving>=0 and Map.inside(ed.cursor):
        var item=ed.doc.units[ed.moving]
        var target=cell_rect(ed.cursor+ed.grab).get_center()
        h.draw_dashed_line(cell_rect(Map.pos(item)).get_center(),target,Text,2,6)
        h.draw_arc(target,Obj.radius(ed.doc,item[0])*size.x,0,TAU,36,h.TEAM[item[1]],3.,true)
        return
    if Map.inside(ed.cursor):
        var r=ed.radius if ed.tab=="terrain" and not ed.bucket else 0
        if ed.tab=="units": r=0 if Obj.air(ed.doc,ed.kind) else Obj.footprint(ed.doc,ed.kind)
        var cells=[ed.cursor]
        if ed.mirror and not (ed.tab=="units" and ed.kind==4): cells.append(ed.reflected(ed.cursor))
        for cell in cells:
            var area=cell_rect(cell,r).intersection(Rect2(start,size*Vector2(Map.W,Map.H)))
            var color=Bright
            if ed.tab=="units": color=h.TEAM[0 if ed.kind==4 else ed.team if cell==ed.cursor else 3-ed.team]
            h.draw_rect(area,Color(color,.27))
            h.draw_rect(area.grow(1),Ink,false,4.)
            h.draw_rect(area.grow(1),color,false,2.)
            h.draw_circle(area.get_center(),3.1,Text)

func paint(canvas,editor):
    h=canvas
    ed=editor
    hint=""
    overlay()
    h.card(Rect2(16,15,1334,69))
    h.logo(Vector2(50,49))
    label("WORLD EDITOR",82,46,21)
    var filename=ed.title.left(22)+("…" if ed.title.length()>22 else "")+("  *" if ed.saved!=ed.doc else "")
    label(filename,83,67,15,Dim,0,false)
    button("new","New",281,29,68,41,false,"Start with open grassland    Ctrl + N")
    button("sample","Sample",356,29,84,41,false,"Restore the Twin Inlet starter map")
    button("open","Open",447,29,72,41,false,"Open a .bwmap file    Ctrl + O")
    button("save","Save",526,29,71,41,false,"Save this map    Ctrl + S")
    button("save_as","Save as",604,29,88,41,false,"Save a copy    Ctrl + Shift + S")
    h.line(Vector2(710,31),Vector2(710,67),Line)
    button("undo","Undo",719,29,59,41,false,"Undo one stroke    Ctrl + Z",not ed.undo_stack.is_empty())
    button("redo","Redo",784,29,57,41,false,"Redo one stroke    Ctrl + Y",not ed.redo_stack.is_empty())
    button("objects","Objects   F4",850,29,113,41,ed.tab=="units","Edit units, buildings and M3 models")
    button("close","Game",972,29,79,41,false,"Keep this draft and return to the match    F3")
    button("stock","Island",1068,29,76,41,false,"Restart the original island match and keep your draft")
    button("play","Playtest     F5",1160,27,170,45,false,"Test the current draft    F3 returns here",true,true)
    h.poly([Vector2(1176,43),Vector2(1185,49),Vector2(1176,55)],Ink)
    h.card(Rect2(1040,100,310,650))
    for i in 3:
        var t=["terrain","units","decor"][i]
        button(t,["Terrain","Units","Scenery"][i],1058+i*92,117,87,40,ed.tab==t,"Switch palette    "+str(i+1))
    var land=ed.tab=="terrain"
    var units=ed.tab=="units"
    label("SURFACES" if land else "PLACEMENT" if units else "DECORATIONS",1060,198,15,Dim)
    var keys=[1,2,3,0,4,5] if land else [1,2,3,4,0]
    if units:
        keys=ed.options.slice(ed.palette_page*6,ed.palette_page*6+6)
        var pages=ceili(ed.options.size()/6.)
        if pages>1:
            button("prev_units","‹",1205,169,35,32)
            label("%d / %d"%[ed.palette_page+1,pages],1268,191,15,Text,.5)
            button("next_units","›",1296,169,35,32)
    for i in keys.size():
        var k=keys[i]
        var x=1059+(i%2)*140
        var y=212+floori(i/2.)*72
        var p=Vector2(x+32,y+32)
        var id=("tile" if land else "unit" if units else "prop")+str(k)
        var name_text=TILES[k] if land else Obj.label(ed.doc,k) if units else PROPS[k]
        var selected=k==(ed.tile if land else ed.kind if units else ed.prop)
        var tip=["Blocks ground movement","Walkable grass","Walkable sand","Paved ground","Blocks ground movement","Walkable bridge over water"][k] if land else ""
        if units: tip=name_text+("    •    Double-click to edit" if k!=4 else "    •    Neutral capture point")
        button(id,"",x,y,132,64,selected,tip)
        if land: swatch(p,k)
        elif not units: icon(p,k)
        elif k==4: h.diamond(Vector2(x+66,y+21),15,Amber)
        else: h.draw_texture_rect(h.portraits[k],Rect2(x+36,y,60,43),false)
        if units: label(h.short(name_text,119,16),x+66,y+57,16,Bright if selected else Text,.5)
        else: label(name_text,x+59,y+38,16,Bright if selected else Text)
    h.line(Vector2(1059,440),Vector2(1330,440),Line)
    if land:
        label("BRUSH SIZE",1060,472,15,Dim)
        for i in 3:
            button("size"+str(i),["1 × 1","3 × 3","5 × 5"][i],1059+i*93,487,86,40,ed.radius==i and not ed.bucket)
        toggle("bucket","Fill connected tiles",541,ed.bucket,"Flood fill a matching area    B")
    elif units:
        button("objects_inline","Edit   F4",1059,447,76,33,false,"Open the Object Editor    F4")
        button("armory","Combat",1141,447,92,33,false,"Weapons and abilities    F6")
        button("models","Models",1239,447,92,33,false,"Models and textures    F7")
        for i in [1,2]:
            button("team"+str(i),"Blue" if i==1 else "Red",1059+(i-1)*140,487,132,40,ed.team==i)
            h.draw_circle(Vector2(1083+(i-1)*140,507),6,h.TEAM[i])
        for i in [1,2]:
            var count=ed.doc.units.filter(func(u):return u[1]==i and u[0]!=0).size()
            label("%d / 14"%count,1125+(i-1)*140,564,18,h.TEAM[i],.5)
    else:
        label("SCENERY",1060,472,15,Dim)
        label("Drag to place. Right-click to erase.",1060,508,16,Text,0,false)
        label("Units can pass through scenery.",1060,535,16,Dim,0,false)
    toggle("mirror","Mirror left and right",594,ed.mirror,"Mirror edits and swap opposing teams    M")
    h.line(Vector2(1059,656),Vector2(1330,656),Line)
    button("triggers","Mission triggers    F8",1059,666,272,35,false,"Edit events, conditions and actions")
    label("Drag to paint. Right-click to sample." if land else "Shift-drag a piece to move it." if units else "Try crystals along the shore.",1060,721,15,Text,0,false)
    label("Ctrl + Z undoes a whole stroke." if not units else "Right-click to remove a piece.",1060,741,15,Dim,0,false)
    h.card(Rect2(16,685,1008,65))
    button("grid","Grid",28,697,68,41,ed.grid,"Toggle the tile grid    G")
    button("paths","Pathing",103,697,91,41,ed.paths,"Highlight water and cliffs    P")
    button("out","−",212,697,40,41,false,"Zoom out")
    button("fit","%d%%"%roundi(ed.FIT*100/ed.zoom),258,697,79,41,false,"Fit map    Home")
    button("in","+",343,697,40,41,false,"Zoom in")
    var pos_text="%02d, %02d"%[ed.cursor.x,ed.cursor.y] if Map.inside(ed.cursor) else "44 × 22"
    label(pos_text,1002,724,16,Dim,1)
    var msg=hint if hint else ed.note if ed.life>0 else ed.problem if ed.problem else "Wheel to zoom    •    Middle-drag to pan    •    F5 to test"
    label(msg.left(67),407,724,16,Red if ed.problem and not hint else Text,0,false)
    if ed.pending:
        h.boxes.clear()
        h.draw_rect(Rect2(0,0,1366,768),Color("061725b9"))
        h.card(Rect2(451,285,464,197))
        label("Discard unsaved edits?",483,342,25)
        label("Cancel to save this map before continuing.",483,375,17,Dim,0,false)
        button("cancel","Cancel",483,411,187,43,false,"",true,true)
        button("discard","Discard edits",684,411,198,43)
    h=null
    ed=null
