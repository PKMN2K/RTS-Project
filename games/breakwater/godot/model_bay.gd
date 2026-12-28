extends Node
## An in-game viewer. Only Apply changes the roster. The clock is stopped while inspecting models.
const C=preload("res://catalog.gd")
const VIEW=Rect2(149,172,676,373)
const FG=Color("eff9fa")
const SUB=Color("a2becf")
const CYAN=Color("64e6ff")
const GOLD=Color("ffcf64")
const RED=Color("ff8876")
const LINE=Color("315365")
var game
var opened=false
var prior_pause=false
var picker:FileDialog
var view:SubViewport
var pivot:Node3D
var actor
var model
var kind=1
var team=1
var factor=1.
var turns=0
var heading=-.82
var pitch=.45
var rotating=false
var facing=false
var status=""
var valid=false
var labels=[]
var clip_index=0
var paused=false
var rate=1.

func connect_to(host):
    game=host
    get_window().files_dropped.connect(dropped)

func create_view():
    view=SubViewport.new()
    view.own_world_3d=true
    view.size=Vector2i(1014,560)
    view.transparent_bg=true
    view.msaa_3d=Viewport.MSAA_2X
    add_child(view)
    pivot=Node3D.new()
    # Rotate the model about its own upright axis before applying the viewer's pitch.
    pivot.rotation_order=EULER_ORDER_XYZ
    view.add_child(pivot)
    var camera=Camera3D.new()
    camera.projection=Camera3D.PROJECTION_ORTHOGONAL
    camera.size=3.8
    view.add_child(camera)
    camera.position=Vector3(0,0,7)
    var sun=DirectionalLight3D.new()
    view.add_child(sun)
    sun.rotation_degrees=Vector3(-42,-27,0)
    sun.light_energy=.99
    var fill=DirectionalLight3D.new()
    view.add_child(fill)
    fill.light_energy=.65
    fill.rotation_degrees=Vector3(-26,135,0)
    var env=WorldEnvironment.new()
    env.environment=Environment.new()
    env.environment.background_mode=Environment.BG_COLOR
    env.environment.ambient_light_source=Environment.AMBIENT_SOURCE_COLOR
    env.environment.ambient_light_color=Color("e4f4ff")
    env.environment.ambient_light_energy=.59
    view.add_child(env)

func open():
    if opened or game.m.winner: return
    prior_pause=game.pause
    game.pause=true
    game.mode=0
    game.dragging=false
    game.panning=false
    opened=true
    if not view: create_view()
    view.render_target_update_mode=SubViewport.UPDATE_ALWAYS
    choose(kind)
    if game.catalog.warnings:
        status=game.catalog.warnings.pop_front()

func close():
    opened=false
    rotating=false
    game.pause=prior_pause
    view.render_target_update_mode=SubViewport.UPDATE_DISABLED
    if actor:
        actor.queue_free()
        actor=null
    model=null

func choose(id):
    kind=id
    var pref=game.catalog.profile.get(C.NAMES[id],{})
    show_asset(game.catalog.active[id],pref.get("scale",1.),pref.get("turns",0))

func show_asset(asset,size_factor=1.,quarter_turns=0):
    status=""
    valid=true
    model=asset
    turns=quarter_turns
    factor=size_factor
    facing=false
    heading=-.8
    pitch=.47
    labels=Array(model.clips.get_animation_list())
    clip_index=maxi(0,labels.find("Stand"))
    rebuild()

func rebuild():
    if actor:
        pivot.remove_child(actor)
        actor.queue_free()
    actor=model.instantiate(team)
    pivot.add_child(actor)
    update_transform()
    play_clip()

func play_clip():
    if labels: actor.play(labels[clip_index],true)

func update_transform():
    var box=model.mesh.get_aabb()
    var s=3.28*minf(1.24,sqrt(factor))/box.size[box.size.max_axis_index()]
    actor.scale=Vector3.ONE*s
    actor.position=-box.get_center()*s
    pivot.rotation=Vector3(pitch,heading+turns*PI*.5,0)

func _process(dt):
    if not opened: return
    if not rotating and not facing: heading=fmod(heading-dt*.23,TAU)
    pivot.rotation=Vector3(pitch,heading+turns*PI*.5,0)
    if not paused:
        actor.advance(dt*rate)
        if labels and not actor.player.is_playing(): play_clip()
    game.hud.queue_redraw()

func dropped(files):
    if game.m.winner or game.editor.opened: return
    for path in files:
        if path.get_extension().to_lower() in ["bwmap","bwobject","bwmodel"]: return
    open()
    for filename in files:
        if filename.get_extension().to_lower()=="m3":
            load_path(filename)
            return
    status="Drop a .m3 file with its DDS files in the same folder."
    valid=false

func load_path(filename):
    var asset=C.Model.new()
    if filename.get_extension().to_lower()!="m3" or not asset.read_file(filename):
        status=asset.error if asset.error else "Choose a .m3 model."
        valid=false
        return
    show_asset(asset)

func browse():
    if not picker:
        picker=FileDialog.new()
        picker.title="Choose a model"
        picker.access=FileDialog.ACCESS_FILESYSTEM
        picker.file_mode=FileDialog.FILE_MODE_OPEN_FILE
        picker.filters=PackedStringArray(["*.m3 ; M3 models"])
        picker.use_native_dialog=true
        picker.file_selected.connect(load_path)
        picker.current_dir=game.catalog.folder
        add_child(picker)
    picker.popup_centered_ratio(.7)

func apply():
    if not valid: return
    game.catalog.set_choice(kind,model,factor,turns)
    var saved=game.catalog.save()
    for unit in game.units.values():
        if game.catalog.slot(unit.spec)==kind: unit.dress(game.catalog)
    game.hud.portraits_update()
    close()
    game.audio.play("order")
    # Name the chosen model even when a map overrides the local skin for this slot.
    var notice=C.NAMES[kind]+"    •    "+game.catalog.active[kind].path.get_file()
    if game.active_map: notice+="    •    Map overrides stay in place"
    game.announce(notice if saved else "Applied for this session only. Could not save settings.")

func act(name):
    match name:
        "back": close()
        "skiff": choose(1)
        "breaker": choose(2)
        "core": choose(0)
        "kestrel": choose(3)
        "default": show_asset(game.catalog.defaults[kind])
        "sample": show_asset(game.catalog.defaults[3])
        "browse": browse()
        "apply": apply()
        "blue","red":
            team=1 if name=="blue" else 2
            rebuild()
        "smaller","larger":
            factor=clampf(factor+(.1 if name=="larger" else -.1),.25,3.)
            update_transform()
        "turn":
            heading=0.
            facing=true
            turns=(turns+1)%4
            update_transform()
        "spin": facing=not facing
        "prev","next":
            if labels:
                clip_index=posmod(clip_index+(1 if name=="next" else -1),labels.size())
                play_clip()

func handle(event):
    if event is InputEventKey and event.pressed and not event.echo:
        if event.keycode in [KEY_ESCAPE,KEY_F2]: close()
        elif event.keycode==KEY_ENTER: apply()
        elif event.keycode==KEY_LEFT: act("prev")
        elif event.keycode==KEY_RIGHT: act("next")
    if event is InputEventMouseMotion:
        game.mouse=event.position
        if rotating:
            heading+=event.relative.x*.012
            pitch=clampf(pitch+event.relative.y*.008,-1.25,1.25)
            facing=true
    if event is InputEventMouseButton and event.button_index==MOUSE_BUTTON_LEFT:
        game.mouse=event.position
        rotating=false
        if event.pressed:
            var id=game.hud.at(event.position)
            if id: act(id)
            elif VIEW.has_point(event.position): rotating=true

func button(h,id,caption,x,y,w,on=false,primary=false):
    var r=Rect2(x,y,w,41)
    var hot=r.has_point(game.mouse)
    h.box(r,(Color("b4f7ff") if hot else CYAN) if primary else (Color("215469") if on or hot else Color("163647")),7,CYAN if on else LINE)
    h.boxes[id]=r
    h.label(caption,r.get_center()+Vector2(0,6),17,h.INK if primary else CYAN if on else FG,true,.5)

func shorten(text,n):
    return text if text.length()<=n else text.left(n-1)+"…"

func paint(h):
    h.boxes.clear()
    h.draw_rect(Rect2(0,0,1366,768),Color("02111fd0"))
    h.card(Rect2(120,65,1126,638))
    h.logo(Vector2(173,114))
    h.label("MODEL BAY",Vector2(211,114),27,FG)
    h.label("Unit appearance",Vector2(212,136),16,SUB,false)
    h.label("MATCH PAUSED",Vector2(1097,120),14,GOLD,true,1)
    button(h,"back","Close",1121,94,96)
    h.line(Vector2(149,153),Vector2(1216,153),LINE)
    h.box(VIEW,Color("0b2637"),10,LINE)
    for i in range(-9,10):
        var x=i*34
        h.line(Vector2(487+x,184),Vector2(487+x,531),Color("1a3848"),1)
    for j in 10:
        var y=212+j*34
        h.line(Vector2(161,y),Vector2(813,y),Color("1a3848"),1)
    for rad in [1.,.78]:
        var ring=PackedVector2Array()
        for i in 97:
            var ang=TAU*i/96.
            ring.append(Vector2(487+242*cos(ang)*rad,406+83*sin(ang)*rad))
        h.draw_polyline(ring,Color("30566a"),1.6,true)
    h.draw_texture_rect(view.get_texture(),VIEW,false)
    h.label("3D PREVIEW",Vector2(170,202),14,SUB)
    h.label("Drag to rotate",Vector2(803,202),15,SUB,false,1)
    h.label(shorten(model.path.get_file(),31),Vector2(169,500),23,FG)
    h.label("%d triangles    /    %d bones    /    %d DDS"%[model.triangles,model.joints.size(),model.images.size()],Vector2(169,525),16,SUB,false)
    button(h,"blue","Blue",646,484,74,team==1)
    button(h,"red","Red",729,484,74,team==2)
    h.label("ANIMATION",Vector2(150,591),15,SUB)
    button(h,"prev","‹",257,563,43)
    button(h,"next","›",582,563,43)
    h.label(shorten(labels[clip_index],26) if labels else "Static mesh",Vector2(441,590),19,FG,true,.5)
    button(h,"spin","Spin" if facing else "Stop spin",650,563,175,not facing)
    h.label("REPLACE MODEL FOR",Vector2(856,193),15,SUB)
    button(h,"skiff","Skiff",856,209,76,kind==1)
    button(h,"breaker","Breaker",939,209,95,kind==2)
    button(h,"kestrel","Kestrel",1041,209,95,kind==3)
    button(h,"core","Core",1143,209,73,kind==0)
    button(h,"browse","Open M3 file…",856,271,360,false,true)
    h.label("Or drop an M3 here. Keep DDS files beside it.",Vector2(856,339),16,SUB,false)
    if kind==3:
        button(h,"default","Restore default",856,359,360)
    else:
        button(h,"sample","Try Kestrel",856,359,175,model.path.get_file()==C.SAMPLE)
        button(h,"default","Restore default",1041,359,175)
    h.line(Vector2(856,421),Vector2(1216,421),LINE)
    h.label("Model scale",Vector2(856,464),18,FG)
    button(h,"smaller","−",1040,437,46)
    h.label("%d%%"%roundi(factor*100),Vector2(1127,465),18,CYAN,true,.5)
    button(h,"larger","+",1170,437,46)
    h.label("Forward axis",Vector2(856,528),18,FG)
    button(h,"turn","Turn 90°    /    %d°"%(turns*90),1040,501,176)
    var summary=["Core   /   Air and ground defense","Ground   /   Hits air and ground","Ground   /   Hits ground only","Aircraft   /   Hits air and ground"]
    h.label(summary[kind],Vector2(856,590),17,CYAN)
    h.line(Vector2(149,620),Vector2(1216,620),LINE)
    h.label(shorten(status,80) if status else "Applies to both teams. Your choice is saved on this device.",Vector2(150,666),17,RED if status else SUB,false)
    if valid: button(h,"apply","Apply to "+C.NAMES[kind],968,638,248,false,true)
    else: h.label("Choose another model",Vector2(1216,665),17,GOLD,true,1)
