extends Control
## Tactical overlay in the same logical canvas as the camera and input events.
const Combat=preload("res://combat_hud.gd")
const BOLD=preload("res://fonts/Barlow-Bold.ttf")
const REG=preload("res://fonts/Barlow-Medium.ttf")
const PANEL=Color("0c2130f9")
const INK=Color("081721")
const MID=Color("193547")
const BORDER=Color("406071")
const WHITE=Color("eff9fa")
const SUB=Color("adc6ce")
const GRAY=Color("7395a4")
const CYAN=Color("64e6ff")
const RED=Color("ff7463")
const GOLD=Color("ffcf64")
const TEAM=[GOLD,CYAN,RED]
const MAP=Rect2(26,637,211,102)
const SHADE=Color("0015235c")
var game
var rules
var boxes={}
var surfaces=[]
var presets={}
var portraits={}
var portrait_views={}
var hint=""
var cast_hint=""
var m
var pos
var map_poly=PackedVector2Array()

func _ready():
    rules=game.rules
    for p in game.island.coast: map_poly.append(on_map(p))
    portraits_update()

func short(s,w,sz):
    if BOLD.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,sz).x<=w: return s
    while s and BOLD.get_string_size(s+"…",HORIZONTAL_ALIGNMENT_LEFT,-1,sz).x>w: s=s.left(-1)
    return s+"…"

func portraits_update(defs={}):
    var types=defs if defs else game.roster
    # Re-render only changed appearances. Searching and switching rows reuse their existing textures.
    for k in portrait_views.keys():
        if types.has(k): continue
        portraits.erase(k)
        portrait_views[k].view.queue_free()
        portrait_views.erase(k)
    for k in types:
        var spec=types[k]
        var signature=[spec.base,spec.footprint,game.catalog.appearance(spec),game.catalog.adjustment(spec)]
        if portrait_views.has(k):
            if portrait_views[k].signature==signature: continue
            portrait_views[k].view.queue_free()
        # Render the actual in-game meshes once from a lower camera for the build cards.
        var view=SubViewport.new()
        view.transparent_bg=true
        view.size=Vector2i(194,139)
        view.own_world_3d=true
        view.render_target_update_mode=SubViewport.UPDATE_ONCE
        view.msaa_3d=Viewport.MSAA_2X
        add_child(view)
        var cam=Camera3D.new()
        cam.projection=Camera3D.PROJECTION_ORTHOGONAL
        cam.size=2.44 if spec.base==3 else 2.16 if spec.base==2 else 1.89
        if not spec.speed: cam.size=5.9 if spec.footprint==2 else 3.3
        view.add_child(cam)
        cam.position=Vector3(-3.2,3.6,5.2)
        cam.look_at(Vector3(0,.6 if spec.speed else cam.size*.33,0))
        var sun=DirectionalLight3D.new()
        view.add_child(sun)
        sun.rotation_degrees=Vector3(-48,-20,0)
        var fill=DirectionalLight3D.new()
        view.add_child(fill)
        fill.light_energy=.53
        fill.rotation_degrees=Vector3(-25,130,0)
        sun.light_energy=.89
        var unit=game.Armor.new()
        view.add_child(unit)
        unit.set_up([0,0,1,k,0,0,0,1,1,0,0,0],game.catalog,spec)
        unit.rotation.y=-.08
        portraits[k]=view.get_texture()
        portrait_views[k]={"view":view,"signature":signature}

func at(p):
    for key in boxes:
        if boxes[key].has_point(p): return key
    return ""

func covered(p):
    for r in surfaces:
        if r.has_point(p): return true
    return false

func box(rect:Rect2,c:Color,rad:=8,line:=Color.TRANSPARENT):
    var key=str(c.to_rgba32())+"."+str(line.to_rgba32())+"."+str(rad)
    if not presets.has(key):
        var style=StyleBoxFlat.new()
        style.bg_color=c
        style.set_corner_radius_all(rad)
        if line.a>0:
            style.set_border_width_all(1)
            style.border_color=line
        presets[key]=style
    draw_style_box(presets[key],rect)

func card(r):
    surfaces.append(r)
    box(Rect2(r.position+Vector2(0,4),r.size),SHADE,12)
    box(r,PANEL,12,Color("4b7486"))

func label(s,p,sz,col=WHITE,bold=true,align=0):
    var f=BOLD if bold else REG
    var w=f.get_string_size(str(s),HORIZONTAL_ALIGNMENT_LEFT,-1,sz).x
    draw_string(f,(p-Vector2(w*align,0)).round(),str(s),HORIZONTAL_ALIGNMENT_LEFT,-1,sz,col)

func poly(pts,col):
    draw_colored_polygon(PackedVector2Array(pts),col)

func line(a,b,c,w:=1.5):
    draw_line(a,b,c,w,true)

func path(pts,col,w):
    draw_polyline(PackedVector2Array(pts),col,w,true)

func diamond(p,r,c):
    poly([p-Vector2(0,r),p+Vector2(r*.79,0),p+Vector2(0,r),p-Vector2(r*.79,0)],c)

func hexagon(p,r,col):
    var a=[]
    for i in 6: a.append(p+Vector2.from_angle(PI/6+i*TAU/6)*r)
    poly(a,col)

func alloy(p,r):
    hexagon(p,r,GOLD)
    hexagon(p,r*.63,Color("a95921"))
    hexagon(p,r*.43,GOLD)

func logo(p):
    hexagon(p,25,Color("124862"))
    hexagon(p,22,Color("12617a"))
    for i in 3:
        var t=p+Vector2(0,i*7-6)
        path([t+Vector2(-13,1),t+Vector2(-5,-3),t+Vector2(4,1),t+Vector2(13,-3)],WHITE if i==0 else CYAN,3.4)

func keycap(s,p,on=false):
    box(Rect2(p-Vector2(10,10),Vector2(20,20)),Color("091d2b"),4,Color("5794a4") if on else Color("405a6a"))
    label(s,p+Vector2(0,5),13,CYAN if on else SUB,true,.5)

func timer(t):
    var s=int(t*.1)
    return "%02d:%02d"%[s/60,s%60]

func quiet_button(key,p,tip):
    var r=Rect2(p-Vector2(18,18),Vector2(36,36))
    boxes[key]=r
    if r.has_point(pos):
        box(r,MID,6)
        hint=tip
    var c=CYAN if r.has_point(pos) else WHITE
    match key:
        "audio":
            poly([p+Vector2(-11,-4),p+Vector2(-6,-4),p+Vector2(0,-10),p+Vector2(0,10),p+Vector2(-6,4),p+Vector2(-11,4)],c)
            if game.audio.mute:
                line(p+Vector2(4,-4),p+Vector2(11,4),RED,2)
                line(p+Vector2(4,4),p+Vector2(11,-4),RED,2)
            else:
                for r2 in [6,11]: draw_arc(p,r2,-.8,.8,14,c,1.85,true)
        "help":
            draw_arc(p,10,0,TAU,32,c,1.8,true)
            label("?",p+Vector2(0,6),17,c,true,.5)
        "pause":
            for i in [-1,1]: box(Rect2(p+Vector2(i*4.7-2.5,-9),Vector2(5,18)),c,1)

func top():
    card(Rect2(16,16,271,68))
    logo(Vector2(51,50))
    label("BREAKWATER",Vector2(86,48),25)
    label("Mission    •    F8 review" if m.goal else "Destroy the red core",Vector2(87,69),16,SUB,false)
    card(Rect2(301,16,123,64))
    var models=Rect2(301,16,123,64)
    boxes["models"]=models
    var hot=models.has_point(pos)
    if hot: hint="Preview or change M3 models    F2"
    label("Models",Vector2(316,54),19,CYAN if hot else WHITE)
    keycap("F2",Vector2(400,48),hot)
    card(Rect2(438,16,490,64))
    for k in [1,2]:
        var left=k==1
        var x=458 if left else 742
        var ratio=m.units[k-1][7]/m.units[k-1][8]
        label("YOUR CORE" if left else "ENEMY CORE",Vector2(x,42),14,TEAM[k])
        label("%d%%"%ceili(100*ratio),Vector2(x+165,42),15,WHITE,true,1)
        box(Rect2(x,52,166,9),INK,3)
        box(Rect2(x,52,166*ratio,9),TEAM[k],3)
        for j in 9: draw_rect(Rect2(x+16.6*(j+1),52,1.7,9),PANEL)
    label(timer(m.tick),Vector2(683,57),24,WHITE,true,.5)
    var edit=Rect2(940,16,82,64)
    card(edit)
    boxes.editor=edit
    hot=edit.has_point(pos)
    if hot: hint="Open the World Editor    F3"
    label("Editor",Vector2(981,42),17,CYAN if hot else WHITE,true,.5)
    keycap("F3",Vector2(981,62),hot)
    card(Rect2(1034,16,316,64))
    alloy(Vector2(1062,47),13)
    label(int(m.gold),Vector2(1082,55),23,GOLD)
    for i in 3:
        var p=Vector2(1149,41+6*i)
        path([p+Vector2(-8,3),p-Vector2(0,1),p+Vector2(8,3)],CYAN,2.1)
    label("%d/%d"%[m.pop,rules.limit],Vector2(1166,54),19)
    line(Vector2(1223,31),Vector2(1223,65),BORDER,1.)
    quiet_button("audio",Vector2(1248,48),"Toggle sound    V")
    quiet_button("help",Vector2(1288,48),"Controls    F1")
    quiet_button("pause",Vector2(1328,48),"Pause    Space")
    if Rect2(1034,16,184,64).has_point(pos):
        hint="Alloy   +%d/s      •      Units deployed"%[m.income]

func on_map(p):
    return MAP.get_center()+p*4.32

func map_world(p):
    return (p-MAP.get_center())/4.32

func minimap():
    card(Rect2(16,626,231,124))
    boxes["map"]=MAP
    box(MAP,Color("115267"),6)
    if game.board:
        draw_texture_rect(game.board.minimap,Rect2(on_map(Vector2(-22,-11)),Vector2(44,22)*4.32),false)
    else:
        poly(map_poly,Color("73a186"))
        for p in game.island.rocks:
            draw_circle(on_map(Vector2(p.x,p.z)),p.y*4.32,Color("415d5c"))
    for i in 7:
        var x=MAP.position.x+i*30
        line(Vector2(x,637),Vector2(x,739),Color("e5fbff18"),1)
    for u in game.units.values():
        var p=on_map(Vector2(u.position.x,u.position.z))
        if u.airborne:
            var forward=Vector2.from_angle(-u.aim)
            var side=forward.orthogonal()
            for size in [6.,4.]:
                poly([p+forward*size,p+(side-forward*.76)*size,p-forward*size*.37,p-(side+forward*.76)*size],INK if size>4 else TEAM[u.team])
        elif not u.structure:
            draw_circle(p,3.9,INK)
            draw_circle(p,2.6,TEAM[u.team])
        else:
            hexagon(p,6 if u.kind else 9,INK)
            hexagon(p,4 if u.kind else 7,TEAM[u.team])
    var objective=on_map(Vector2(game.objective.x,game.objective.z))
    diamond(objective,7,INK)
    diamond(objective,5,TEAM[int(m.held)])
    var size=Vector2(1,.77)*game.zoom*4.32
    var rect=Rect2(on_map(game.focus+Vector2(0,.82*game.zoom/game.FULL))-size*.5,size).intersection(MAP)
    if game.zoom<game.FULL: draw_rect(rect,WHITE,false,1.35)
    if MAP.has_point(pos): hint="Click to focus    •    Right-click to send orders"

func command(key,x,caption,hot,tip,on):
    var r=Rect2(x,667,79,66)
    var over=r.has_point(pos)
    boxes[key]=r
    box(r,Color("175167") if on else (Color("254e60") if over else MID),7,CYAN if on or over else BORDER)
    if over: hint=tip
    var p=Vector2(x+30,691)
    var c=CYAN if on or over else WHITE
    match key:
        "move":
            for off in [-4,4]: path([p+Vector2(off-5,-9),p+Vector2(off+3,0),p+Vector2(off-5,9)],c,2.6)
        "advance":
            draw_arc(p,8.2,0,TAU,32,c,2.1,true)
            for i in 4:
                var v=Vector2.from_angle(i*PI*.5)
                line(p+v*5,p+v*12,c,1.7)
        "hold":
            var q=[p+Vector2(-9,-9),p+Vector2(9,-9),p+Vector2(8,3),p+Vector2(0,10),p+Vector2(-8,3),p+Vector2(-9,-9)]
            path(q,c,2.2)
            line(p-Vector2(0,5),p+Vector2(0,4),c,2.4)
    keycap(hot,Vector2(x+62,684),over or on)
    label(caption,Vector2(x+39,722),15,c,true,.5)

func selection():
    card(Rect2(259,626,582,124))
    label("SQUAD",Vector2(278,654),14,SUB)
    label("%02d"%game.picked.size(),Vector2(340,654),16,CYAN)
    boxes.all=Rect2(414,635,125,26)
    label("Select all",Vector2(505,654),15,CYAN if boxes.all.has_point(pos) else WHITE,false,1)
    keycap("F",Vector2(523,648))
    if boxes.all.has_point(pos): hint="Select all units"
    var squad=game.pages[game.page].duplicate()
    if not game.page: squad=[1,2,3]
    for i in squad.size():
        var k=squad[i]
        var key="pick_"+str(k)
        var x=274+i*91
        var r=Rect2(x,667,85,66)
        boxes[key]=r
        var over=r.has_point(pos)
        var n=0
        var hp=0
        var cap=0
        for id in game.picked:
            if game.units[id].kind==k:
                n+=1
                hp+=game.units[id].hp
                cap+=game.units[id].max_hp
        box(r,Color("143b50") if n else Color("122b3b"),7,CYAN if over else BORDER)
        if over: hint="Select all   •   "+game.roster[k].name+"    "+str(i+1)
        draw_texture_rect(portraits[k],Rect2(x+1,673,54,40),false,WHITE if n else Color("7891a3"))
        label("×%d"%n,Vector2(x+65,701),16,WHITE if n else GRAY,true,.5)
        box(Rect2(x+8,721,69,4),INK,2)
        if cap: box(Rect2(x+8,721,69.*hp/cap,4),CYAN,2)
    line(Vector2(552,642),Vector2(552,733),BORDER,1.)
    label("ORDERS",Vector2(570,654),14,SUB)
    command("move",570,"Move","M","Move without stopping to fire",game.mode==game.MOVE)
    command("advance",657,"Attack","A","Advance and engage enemies",game.mode==game.ADVANCE)
    command("hold",744,"Hold","H","Stop here and defend",false)

func produce(k,x,hotkey):
    var r=Rect2(x,667,149,66)
    var hot=r.has_point(pos)
    var spec=game.roster[k]
    var title=spec.name
    boxes["train_"+str(k)]=r
    var cost=int(rules.cost[k])
    var ready=game.factory_ready(k) and m.gold>=cost and m.pop+m.queue.size()<rules.limit and m.queue.size()<rules.slots
    var c=GOLD if ready else GRAY
    if hot:
        var producer=game.roster[spec.producer].name if spec.producer>=0 else ""
        hint=title+"   •   "+game.MapData.Obj.TARGETS[spec.targets]
        if producer: hint+="   •   %s   •   %.1fs"%[producer,rules.time[k]*.1]
        else: hint+="   •   Map placement only"
    box(r,Color("26536a") if hot else MID,7,CYAN if hot else BORDER)
    draw_texture_rect(portraits[k],Rect2(x+1,678,62,45),false,WHITE if ready else Color("8a9ca9"))
    label(short(title,80,16),Vector2(x+63,693),16,WHITE if ready else SUB)
    if not game.factory_ready(k):
        label("Map only" if spec.producer<0 else "No facility",Vector2(x+63,718),14,SUB)
        return
    alloy(Vector2(x+72,714),6.5)
    label(cost,Vector2(x+84,719),15,c)
    keycap(hotkey,Vector2(x+133,714),hot)

func production():
    card(Rect2(853,626,497,124))
    if game.pages.size()>1:
        for i in 2:
            var key="next_page" if i else "prev_page"
            var r=Rect2(869+i*94,632,32,29)
            boxes[key]=r
            if r.has_point(pos): hint="Cycle squad and production cards    Tab"
            box(r,MID,5,CYAN if r.has_point(pos) else BORDER)
            label("›" if i else "‹",r.get_center()+Vector2(0,6),23,CYAN,true,.5)
        label("%d / %d"%[game.page+1,game.pages.size()],Vector2(932,653),15,WHITE,true,.5)
        if not m.queue: label("Tab   •   More units",Vector2(1013,653),15,SUB)
    else: label("PRODUCTION",Vector2(873,654),14,SUB)
    var q=m.queue
    if q.size():
        var k=q[0]
        var frac=1.-m.left/rules.time[int(k)]
        label("%.1fs"%(m.left*.1),Vector2(1031,654),15,WHITE,true,1)
        box(Rect2(1044,645,124,6),INK,3)
        if frac>0: box(Rect2(1044,645,124*frac,6),CYAN,3)
        for i in q.size():
            hexagon(Vector2(1188+i*22,648),8,[WHITE,CYAN,GOLD,Color("c5acff")][int(q[i])%4])
        boxes.cancel=Rect2(1290,633,44,28)
        label("×",Vector2(1315,655),23,RED if boxes.cancel.has_point(pos) else SUB,true,.5)
        if boxes.cancel.has_point(pos): hint="Cancel last order and refund    Backspace"
    else:
        label("+%d alloy/s"%[m.income],Vector2(1330,654),15,GOLD,true,1)
    var options=game.pages[game.page]
    for i in options.size(): produce(options[i],870+157*i,["Q","W","E"][i])

func flash(p,tone,t):
    for i in 8:
        var d=Vector2.from_angle(i*TAU/8+.27)
        var q=p+d*(7+i*2)*t
        draw_circle(q,(1.-t)*7,tone)
    draw_circle(p,6*(1.-t),WHITE)

func feedback():
    var scale_factor=game.FULL/game.cam.size
    for u in game.units.values():
        var has=u.uid in game.picked
        var hover=u.uid==game.hover
        if u.airborne and (hover or has):
            var foot=game.screen(Vector3(u.position.x,.12,u.position.z))
            var above=game.screen(u.position)
            draw_dashed_line(above,foot,Color(TEAM[u.team],.85),1.6,4.)
            draw_circle(foot,4,INK)
            draw_circle(foot,2.8,TEAM[u.team])
        if not u.structure and not hover and not has and u.hp==u.max_hp and u.team==1: continue
        var p=game.screen(u.position+Vector3.UP*(1.35 if not u.structure else 2.5 if u.spec.footprint==1 else 4.0))
        p.y-=12*scale_factor
        var w=(37 if u.kind else 86)*minf(1.5,scale_factor)
        if u.kind or u.hp!=u.max_hp:
            box(Rect2(p.x-w*.5-2,p.y-2,w+4,8),INK,3)
            box(Rect2(p.x-w*.5,p.y,w*u.hp/u.max_hp,4),TEAM[u.team],1)
        if hover and not game.dragging:
            var name=u.spec.name+"   %d / %d"%[u.hp,u.max_hp]
            var width=REG.get_string_size(name,HORIZONTAL_ALIGNMENT_LEFT,-1,14).x+20
            box(Rect2(p-Vector2(width*.5,33),Vector2(width,25)),PANEL,6)
            label(name,p-Vector2(0,15),14,WHITE,false,.5)
    var cap=game.screen(game.objective+Vector3(0,2.45,0))-Vector2(0,21)
    # Keep the tag clear of aircraft that cross the relay.
    for u in game.units.values():
        if not u.airborne: continue
        var plane=game.screen(u.position+Vector3.UP*.45)
        if absf(plane.x-cap.x)<76+32*scale_factor and absf(plane.y-cap.y)<14+39*scale_factor:
            cap=game.screen(game.objective+Vector3(0,0,3.85))+Vector2(0,17)
            break
    var col=TEAM[int(m.held)]
    var title=["NEUTRAL","SECURED","HOSTILE"][int(m.held)]
    if abs(m.power)>0 and abs(m.power)<rules.capture: title="%d%%"%roundi(abs(m.power)*100./rules.capture)
    var tag="RELAY   "+title
    var tw=BOLD.get_string_size(tag,HORIZONTAL_ALIGNMENT_LEFT,-1,13).x+42
    box(Rect2(cap-Vector2(tw*.5,14),Vector2(tw,27)),PANEL,7)
    diamond(cap+Vector2(14-tw*.5,-1),6,col)
    label(tag,cap+Vector2(8,4),13,col,true,.5)
    if abs(m.power)>0:
        var rw=(tw-12)*abs(m.power)/rules.capture
        box(Rect2(cap.x-tw*.5+6,cap.y+9,rw,3),RED if m.power<0 else CYAN,1)
    for q in game.pulses:
        var p=game.screen(game.ground(q[0])+Vector3.UP*q[3])
        var r=(13+23*q[1])*scale_factor
        var color=RED if q[2]==game.TARGET else CYAN
        color.a=1-q[1]/.82
        for i in 4:
            draw_arc(p,r,i*PI*.5+.21,(i+1)*PI*.5-.21,16,color,3,true)
        draw_circle(p,3,color)
    for fx in game.effects:
        var p=game.screen(fx[0])
        var t=fx[3]
        var c=TEAM[fx[2]]
        if fx[1]==0:
            var to=game.screen(fx[4])
            var k=minf(t/.105,1.)
            if k<1.:
                var a=p.lerp(to,maxf(.15,k-.38))
                var b=p.lerp(to,maxf(.26,k))
                line(a,b,c,5.6)
                line(a,b,WHITE,2.3)
            else: flash(to,GOLD,(t-.105)/.135)
        elif fx[1]==1:
            t/=.65
            for j in 7:
                var v=p+Vector2.from_angle(j*TAU/7)*t*scale_factor*28-Vector2(0,24*t)
                draw_circle(v,(1.-t)*19*scale_factor,Color(Color("232b3d"),1-t))
            if t<.7: flash(p,Color("ff932f"),t/.7)
        else:
            draw_arc(p,(6+45*t)*scale_factor,0,TAU,36,Color(c,1-t/.52),2,true)
    Combat.paint(self)
    if game.dragging:
        var r=Rect2(game.origin,pos-game.origin).abs()
        draw_rect(r,Color("2deaff33"))
        draw_rect(r,CYAN,false,1.6)
    if game.mode and not covered(pos):
        draw_arc(pos,12,0,TAU,32,Color("092030"),4,true)
        draw_arc(pos,12,0,TAU,32,CYAN,2,true)

func buttons():
    var text=""
    var caster=game.caster()
    if caster: Combat.card(self,caster)
    if game.mode==game.Gear.CAST:
        text=cast_hint
        if game.message_left>0: text=game.messages
    elif game.mode:
        text="Choose a move destination    •    Esc to cancel" if game.mode==game.MOVE else "Choose an attack destination    •    Esc to cancel"
    elif game.message_left>0: text=game.messages
    elif not game.active: text="Right-click to advance   •   Capture with ground units"
    elif not m.winner and m.wave: text="Next wave   "+timer(m.wave+9)
    if hint: text=hint
    if text:
        var w=REG.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,16).x+36
        var y=514 if caster else 580
        box(Rect2(683-w*.5,y,w,32),PANEL,15,Color("547383"))
        label(text,Vector2(683,y+22),16,WHITE,false,.5)

func option(id,text,x,y,w,primary=false):
    var r=Rect2(x,y,w,48)
    boxes[id]=r
    var over=r.has_point(pos)
    box(r,(WHITE if over else CYAN) if primary else (Color("294e66") if over else MID),8,WHITE if over else BORDER)
    label(text,r.get_center()+Vector2(0,6),18,INK if primary else WHITE,true,.5)

func dialog():
    boxes.clear()
    draw_rect(Rect2(0,0,1366,768),Color("071521ae"))
    var win=m.winner==1
    if m.winner:
        card(Rect2(450,226,466,316))
        logo(Vector2(683,274))
        label("VICTORY" if win else "DEFEAT",Vector2(683,351),44,CYAN if win else RED,true,.5)
        var ending=game.mission_text(m.ending) if m.ending else "Enemy core destroyed" if win else "Your core was destroyed"
        label(short(ending,434,20),Vector2(683,387),20,WHITE,false,.5)
        label("%s     /     %d units destroyed"%[timer(m.tick),int(m.kills)],Vector2(683,423),17,SUB,false,.5)
        option("restart","Play again    R",483,461,247,true)
        option("quit","Quit",744,461,137)
        option("editor","World Editor    F3",483,554,398)
        return
    card(Rect2(378,130,610,546))
    option("editor","World Editor    F3",414,613,537)
    label("FIELD GUIDE" if game.show_help else "PAUSED",Vector2(414,184),30)
    label(short(game.mission_text(m.goal),534,20) if m.goal else "Destroy the red core. Keep your blue core intact.",Vector2(415,220),20,CYAN,false)
    label("Hold the relay with tanks for %ds to earn %d → %d alloy/s."%[rules.capture*.1,rules.base,rules.base+rules.bonus],Vector2(415,250),18,WHITE,false)
    label("Enemy waves advance every %ds after the first %ds."%[rules.interval*.1,rules.first*.1] if m.wave else "Automatic enemy waves are disabled for this mission.",Vector2(415,276),18,WHITE,false)
    line(Vector2(416,300),Vector2(950,300),BORDER)
    var rows=[
        ["Click or drag   /   Shift","Select vehicles   /   Add or remove"],
        ["Right-click   /   A","Attack-move or focus a target"],
        ["M   /   H","Move without firing   /   Hold"],
        ["F   /   1   /   2   /   3","All units   /   Select by card on current page"],
        ["Q   /   W   /   E","Train by card   •   Tab changes pages"],
        ["Z   /   X   /   C","Cast selected powers   •   Esc cancels"],
        ["F4   /   F6","Objects   /   Weapons and abilities"],
        ["Wheel   /   Middle drag","Zoom   /   Pan   •   Home resets"],
        ["Space   /   F11   /   V","Pause   /   Fullscreen   /   Sound"]]
    for i in rows.size():
        label(rows[i][0],Vector2(416,326+i*26),16,GOLD)
        label(rows[i][1],Vector2(627,326+i*26),17,WHITE,false)
    option("resume","Resume",414,553,235,true)
    option("restart","Restart    R",661,553,166)
    option("quit","Quit",839,553,112)

func mission():
    var y=94
    if m.goal:
        var text=game.mission_text(m.goal)
        var width=clampf(BOLD.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,19).x+156,368,1000)
        var x=683-width*.5
        box(Rect2(x,y,width,41),PANEL,8,BORDER)
        label("COMPLETE" if m.done else "OBJECTIVE",Vector2(x+17,y+26),15,CYAN if m.done else Color("ffcb79"))
        line(Vector2(x+110,y+9),Vector2(x+110,y+32),BORDER)
        label(short(text,width-145,19),Vector2(x+126,y+27),19,WHITE)
        y+=47
    if game.briefing():
        var text=game.briefing()
        var width=clampf(REG.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,18).x+40,244,998)
        box(Rect2(683-width*.5,y,width,34),PANEL,8,BORDER)
        label(short(text,width-25,18),Vector2(683,y+23),18,CYAN,false,.5)

func _draw():
    boxes.clear()
    surfaces.clear()
    m=game.m
    pos=game.mouse
    hint=""
    if game.editor.opened:
        if game.editor.objects.visible or game.editor.triggers.visible: return
        game.editor.panel.paint(self,game.editor)
        return
    if m.is_empty(): return
    feedback()
    if game.bay.opened:
        game.bay.paint(self)
        return
    # Keep the targeting rings behind the entire command bar, including the caster card.
    cast_hint=Combat.target(self) if game.mode==game.Gear.CAST else ""
    top()
    mission()
    minimap()
    selection()
    production()
    if game.pause or m.winner: dialog()
    else: buttons()
