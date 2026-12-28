extends Node3D
const MapData=preload("res://map_data.gd")
const Gear=MapData.Obj.Gear
const Board=preload("res://map_board.gd")
const Isle=preload("res://island.gd")
const Armor=preload("res://armor.gd")
const PanelLayer=preload("res://panel.gd")
const Sounds=preload("res://sound.gd")
enum { RESET, STEP, TRAIN, MOVE, ADVANCE, TARGET, HOLD, CANCEL, MAP }
const FULL=52.0
const CENTER=Vector2(683,384)
var catalog=preload("res://catalog.gd").new()
var bay=preload("res://model_bay.gd").new()
var cam=Camera3D.new()
var island=Isle.new()
var editor=preload("res://world_editor.gd").new()
var active_map={}
var dispatches=[]
var notice_until=0
var roster={}
var pages=[]
var page=0
var board
var objective=Vector3.ZERO
var hud=PanelLayer.new()
var audio=Sounds.new()
var units={}
var picked=[]
var m={}
var rules={}
var active=false
var pause=false
var mode=0
var phase=0.
var elapsed=0.
var zoom=FULL
var focus=Vector2.ZERO
var panning=false
var dragging=false
var origin=Vector2.ZERO
var mouse=Vector2(-1,-1)
var messages=""
var message_left=0.
var pulses=[]
var effects=[]
var flights=[]
var spells=[]
var cast_slot=0
var source_id=0
var show_help=false
var hover=0

func _ready():
    if not catalog.start():
        push_error(catalog.error)
        set_process(false)
        set_process_unhandled_input(false)
        var notice=Label.new()
        notice.text=catalog.error+"\nKeep the models folder beside Breakwater and restart."
        notice.position=Vector2(65,96)
        add_child(notice)
        return
    add_child(audio)
    add_child(island)
    add_child(cam)
    cam.projection=Camera3D.PROJECTION_ORTHOGONAL
    cam.keep_aspect=Camera3D.KEEP_WIDTH
    cam.near=15
    cam.far=100
    camera_update()
    restart()
    var layout=JSON.parse_string(BreakwaterSim.dispatch(MAP,0,0,0,0))
    rules=layout.rules
    island.set_up(layout)
    island.animate(0,0)
    var layer=CanvasLayer.new()
    add_child(layer)
    hud.game=self
    layer.add_child(hud)
    hud.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    hud.mouse_filter=Control.MOUSE_FILTER_IGNORE
    add_child(bay)
    bay.connect_to(self)
    add_child(editor)
    editor.connect_to(self)
    if "--trigger-editor" in OS.get_cmdline_user_args(): editor.start_triggers()
    elif "--model-manager" in OS.get_cmdline_user_args(): editor.start_models()
    elif "--weapons-editor" in OS.get_cmdline_user_args(): editor.start_objects(true)
    elif "--object-editor" in OS.get_cmdline_user_args(): editor.start_objects()
    elif "--world-editor" in OS.get_cmdline_user_args(): editor.open()
    if catalog.warnings:
        push_warning(str(catalog.warnings))
        announce("Model restored. Open Models for details.")
    if "--smoke" in OS.get_cmdline_user_args(): call_deferred("smoke")

func show_field(enabled):
    for part in island.get_children():
        if part is MeshInstance3D: part.visible=enabled and not active_map
    if board: board.visible=enabled
    for u in units.values(): u.visible=enabled

# Launch before replacing the display so a rejected draft leaves the old match playable.
func test_map(d):
    var initial=MapData.launch(d)
    if not initial: return false
    active_map=d.duplicate(true)
    objective=MapData.relay(d)
    if board: board.free()
    board=Board.new()
    add_child(board)
    board.repaint(d)
    restart(initial)
    show_field(true)
    return true

func stock_match():
    active_map={}
    objective=Vector3.ZERO
    if board:
        board.free()
        board=null
    restart()
    show_field(true)

func restart(initial={}):
    if active_map and not initial: initial=MapData.launch(active_map)
    for u in units.values(): u.queue_free()
    units.clear()
    effects.clear()
    flights.clear()
    spells.clear()
    source_id=0
    pulses.clear()
    picked.clear()
    mouse=Vector2(-1,-1)
    mode=0
    pause=false
    show_help=false
    active=not active_map.is_empty() and active_map.triggers.any(func(r): return r.enabled)
    dispatches.clear()
    notice_until=0
    phase=0.
    elapsed=0.
    dragging=false
    panning=false
    message_left=0.
    zoom=FULL
    focus=Vector2.ZERO
    camera_update()
    roster=Gear.effective(active_map.types,active_map.book) if active_map else MapData.Obj.defaults()
    var ids=[1,3,2]
    for k in MapData.Obj.keys(roster):
        if k>=MapData.Obj.FIRST and roster[k].speed: ids.append(k)
    pages.clear()
    for i in range(0,ids.size(),3): pages.append(ids.slice(i,i+3))
    page=0
    sync(RESET,0,Vector2.ZERO,initial)
    rules=JSON.parse_string(BreakwaterSim.dispatch(MAP,0,0,0,0)).rules
    hud.rules=rules
    if hud.is_inside_tree(): hud.portraits_update()
    select_all(false)

func camera_update():
    var limit=Vector2(1,.52)*(FULL-zoom)*.5
    focus=focus.clamp(-limit,limit)
    var target=ground(focus)+Vector3(0,0,.82*zoom/FULL)
    cam.position=target+Vector3(0,44,41)
    cam.size=zoom
    cam.look_at(target)

func ground(v): return Vector3(v.x,0,v.y)
func screen(p): return cam.unproject_position(p)
func world(p):
    var v=cam.project_ray_origin(p)
    var d=cam.project_ray_normal(p)
    var result=v-d*v.y/d.y
    return Vector2(result.x,result.z)

func announce(text):
    messages=text
    message_left=2.0

func select_all(sound=true,kind=0):
    mode=0
    picked.clear()
    for u in units.values():
        if u.team==1 and not u.structure and (not kind or u.kind==kind): picked.append(u.uid)
    if sound: audio.play("select")

func mask():
    var bits=0
    for id in picked: bits|=1<<id
    return bits

func player(id):
    return units.has(id) and not units[id].structure and units[id].team==1

func effect(p,kind,team,dest=Vector3.ZERO):
    effects.append([p,kind,team,0.,dest])

# Mixed selections expose the first caster's card. One command only spends one unit's energy.
func caster():
    for id in picked:
        if units.has(id) and units[id].spec.slots.count(0)<3: return units[id]
    return null

func prepare_cast(slot):
    var u=caster()
    if not u or not u.spec.slots[slot]:
        announce("Select a unit with a power in this slot")
        return
    var a=active_map.book[u.spec.slots[slot]]
    if u.frozen or u.cooldown[slot] or u.energy<a.cost:
        announce("In stasis" if u.frozen else "%.1f s remaining"%(u.cooldown[slot]*.1) if u.cooldown[slot] else "Needs %d energy"%a.cost)
        audio.play("error")
        return
    mode=Gear.CAST
    dragging=false
    cast_slot=slot
    source_id=u.uid
    if a.aim==Gear.SELF: cast_at(Vector2.ZERO,0)
    else:
        message_left=0.
        audio.play("select")

func cast_at(point,id):
    if not units.has(source_id):
        mode=0
        return
    var u=units[source_id]
    var a=active_map.book[u.spec.slots[cast_slot]]
    var x=id if a.aim==Gear.UNIT else roundi(point.x*100)
    var z=roundi(point.y*100)
    var before=m
    m=JSON.parse_string(BreakwaterSim.dispatch(Gear.CAST,1<<source_id,cast_slot,x,z))
    if m.result:
        var errors={4:"Choose a valid target",7:"Ability is cooling down",8:"Not enough energy",
            9:"Target out of range",10:"Caster in stasis",11:"No eligible targets"}
        announce(errors.get(int(m.result),"Cannot cast here"))
        audio.play("error")
        return
    var center=ground(point)
    if a.aim==Gear.SELF: center=u.goal
    elif a.aim==Gear.UNIT: center=units[id].goal
    var points=[]
    for k in units:
        if int(m.affected) & (1<<k): points.append(units[k].goal+Vector3.UP*.7)
    spells.append([u.goal+Vector3.UP,center,points,0.,a])
    var clip=u.actor.action_clip(Gear.KEYS[cast_slot])
    if clip:
        u.actor.play(clip,true)
        u.fire_time=minf(.9,u.actor.player.current_animation_length)
    active=true
    mode=0
    announce(a.name+"    •    "+str(points.size())+" affected")
    audio.play("power")
    receive_snapshot(Gear.CAST,before)

func sync(op,target=0,point=Vector2.ZERO,initial={}):
    var x=roundi(point.x*100)
    var z=roundi(point.y*100)
    var before=m
    m=initial if initial else JSON.parse_string(BreakwaterSim.dispatch(op,mask(),target,x,z))
    if op!=RESET and op!=STEP:
        if m.result!=0:
            announce(["","Insufficient alloy","Unit cap reached","Queue full","No valid target","No selected weapon can hit that target","Required production building is missing"][int(m.result)])
            audio.play("error")
            return false
        if op!=CANCEL: active=true
        audio.play("order")
        return true
    return receive_snapshot(op,before)

func mission_text(id): return MapData.Triggers.message(active_map,id)

func briefing(): return dispatches[0] if dispatches else ""

func receive_snapshot(op,before):
    if dispatches and m.tick>=notice_until:
        dispatches.pop_front()
        notice_until=m.tick+30
    for id in m.notes:
        if not dispatches: notice_until=m.tick+30
        if dispatches.size()>=8: dispatches.remove_at(1)
        dispatches.append(mission_text(id))
    # Resolve events before removing casualties. A lethal shot still needs both endpoints.
    for row in m.units:
        var id=int(row[0])
        if not row[7]: continue
        if units.has(id) and units[id].serial!=row[1]: remove_unit(id)
        if not units.has(id):
            var u=Armor.new()
            units[id]=u
            add_child(u)
            u.set_up(row,catalog,roster[int(row[3])])
            if op!=RESET:
                effect(u.position,2,u.team)
                if u.team==1: audio.play("spawn")
        units[id].receive(row,op==Gear.CAST)
    for row in m.units:
        var id=int(row[0])
        var victim=int(row[10])
        if victim and units.has(id) and units.has(victim):
            var u=units[id]
            var start=u.goal+Vector3.UP*(.87 if u.kind else 2.5)
            var hit=units[victim].goal+Vector3.UP*(.6 if units[victim].kind else 1.6)
            if u.spec.weapon or u.spec.shot or u.spec.blast or u.spec.tint:
                flights.append([start,hit,u.spec,0.,int(row[16]),victim,units[victim].serial,u.team,int(m.tick)])
            else: effect(start,0,u.team,hit)
            audio.play("fire")
    for row in m.units:
        if not row[7] and units.has(int(row[0])): remove_unit(int(row[0]))
    if m.winner and not before.get("winner",0):
        audio.play("win" if m.winner==1 else "lose")
        mode=0
        dragging=false
        panning=false
    if m.held and before.get("held",0)!=m.held:
        announce("Relay captured   +%d alloy/s"%rules.bonus if m.held==1 else "Enemy controls the relay")
        audio.play("relay")
    return true

func remove_unit(id):
    var u=units[id]
    effect(u.position,1,u.team)
    audio.play("burst")
    if mode==Gear.CAST and source_id==id: mode=0
    picked.erase(id)
    units.erase(id)
    u.queue_free()

func choose_unit(p):
    var near=0
    var dist=9999.
    for u in units.values():
        var center=screen(u.position+Vector3.UP*(.45 if u.kind else 1.33))
        var d=center.distance_to(p)
        if d < maxf(18,(1. if u.kind else 2.55)*1366/cam.size) and d<dist:
            near=u.uid
            dist=d
    return near

func order(p,enemy=0):
    if not picked:
        announce("Select a blue unit or press F")
        audio.play("error")
        return
    var op=mode if mode else ADVANCE
    if enemy and op!=MOVE:
        op=TARGET
        p=Vector2(units[enemy].position.x,units[enemy].position.z)
    p=p.clamp(Vector2(-21,-10),Vector2(21,10))
    if sync(op,enemy,p):
        var altitude=units[enemy].position.y if op==TARGET else 0.
        pulses.append([p,0.,op,altitude])
        mode=0

func factory_ready(k):
    for u in units.values():
        if u.team==1 and u.kind==roster[k].producer: return true
    return false

func train_slot(slot):
    if slot>=pages[page].size(): return
    var k=pages[page][slot]
    if roster[k].producer<0: announce(roster[k].name+" is available at map start only")
    else: sync(TRAIN,k)

func action(name):
    if name.begins_with("cast"):
        prepare_cast(int(name.right(1)))
        return
    if name.begins_with("train_") or name.begins_with("pick_"):
        var slot=pages[page].find(int(name.get_slice("_",1)))
        if slot>=0:
            if name.begins_with("train_"): train_slot(slot)
            else: select_all(true,pages[page][slot])
        return
    match name:
        "next_page": page=(page+1)%pages.size()
        "prev_page": page=posmod(page-1,pages.size())
        "editor": editor.open()
        "models": bay.open()
        "pause":
            pause=not pause
            show_help=false
            dragging=false
            panning=false
            mode=0
        "help":
            show_help=not show_help
            pause=show_help
            dragging=false
            panning=false
        "audio":
            audio.mute=not audio.mute
            if not audio.mute: audio.play("select")
        "restart": restart()
        "quit": editor.request_quit()
        "resume":
            pause=false
            show_help=false
        "skiff": train_slot(0)
        "breaker": train_slot(2)
        "kestrel": train_slot(1)
        "cancel": sync(CANCEL)
        "all": select_all()
        "light","heavy","air":
            var index=["light","air","heavy"].find(name)
            if index<pages[page].size(): select_all(true,pages[page][index])
        "hold":
            mode=0
            if picked: sync(HOLD)
            else: announce("Select a squad first")
        "move","advance":
            if not picked:
                announce("Select a squad first")
                return
            mode=ADVANCE if name=="advance" else MOVE
            audio.play("select")
        "map": pass

func select_area(p,shift):
    var box=Rect2(origin,p-origin).abs()
    if not shift: picked.clear()
    if p.distance_to(origin)<7:
        var id=choose_unit(p)
        if player(id):
            if shift and id in picked: picked.erase(id)
            elif id not in picked: picked.append(id)
        elif id and units[id].structure and units[id].team==1:
            var building=units[id].kind
            if units[id].spec.slots.count(0)<3: picked=[id]
            var trains=[]
            for k in roster:
                if roster[k].producer==building: trains.append(roster[k].name)
            var msg=roster[building].name+"  •  +%d alloy/s"%roster[building].income
            if trains: msg+="  •  Trains "+", ".join(trains).left(65)
            announce(msg)
    else:
        for u in units.values():
            if player(u.uid) and box.has_point(screen(u.position)) and u.uid not in picked: picked.append(u.uid)
    if picked: audio.play("select")

func _unhandled_input(e):
    if editor.opened:
        editor.handle(e)
        return
    if bay.opened:
        bay.handle(e)
        return
    if e is InputEventKey and e.pressed and not e.echo and e.keycode in [KEY_F3,KEY_F4,KEY_F6,KEY_F7,KEY_F8]:
        editor.open()
        if e.keycode==KEY_F4: editor.act("objects")
        if e.keycode==KEY_F6: editor.act("armory")
        if e.keycode==KEY_F7: editor.act("models")
        if e.keycode==KEY_F8: editor.act("triggers")
        return
    if e is InputEventKey and e.pressed and not e.echo and e.keycode==KEY_F2:
        bay.open()
        return
    if e is InputEventKey and e.pressed and not e.echo:
        if e.keycode==KEY_F11:
            var win=get_window()
            win.mode=Window.MODE_WINDOWED if win.mode==Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN
            return
        if m.winner:
            if e.keycode in [KEY_R,KEY_ENTER]: restart()
            return
        if e.keycode==KEY_ESCAPE and (mode or dragging):
            mode=0
            dragging=false
            return
        if e.keycode in [KEY_ESCAPE,KEY_SPACE]: action("pause")
        elif e.keycode==KEY_F1: action("help")
        elif pause:
            if e.keycode==KEY_R: restart()
        else:
            var hot=[KEY_Z,KEY_X,KEY_C].find(e.keycode)
            if hot>=0:
                prepare_cast(hot)
                return
            var keys={KEY_TAB:"next_page",KEY_Q:"skiff",KEY_E:"breaker",KEY_W:"kestrel",KEY_3:"air",KEY_F:"all",KEY_1:"light",KEY_2:"heavy",
                KEY_H:"hold",KEY_A:"advance",KEY_M:"move",KEY_BACKSPACE:"cancel",KEY_V:"audio"}
            if keys.has(e.keycode): action(keys[e.keycode])
            if e.keycode==KEY_HOME:
                focus=Vector2.ZERO
                zoom=FULL
                camera_update()
    if e is InputEventMouseMotion:
        mouse=e.position
        if panning:
            focus+=world(past_mouse(e))-world(mouse)
            camera_update()
    if not e is InputEventMouseButton: return
    mouse=e.position
    if e.button_index==MOUSE_BUTTON_MIDDLE:
        panning=e.pressed and not pause and not m.winner
        return
    if not e.pressed:
        if e.button_index==MOUSE_BUTTON_LEFT and dragging:
            dragging=false
            select_area(mouse,e.shift_pressed)
        return
    if mode==Gear.CAST and e.button_index==MOUSE_BUTTON_RIGHT:
        mode=0
        return
    var name=hud.at(mouse)
    if name:
        if name=="map":
            var p=hud.map_world(mouse)
            if e.button_index==MOUSE_BUTTON_RIGHT: order(p)
            elif e.button_index==MOUSE_BUTTON_LEFT:
                focus=p
                zoom=minf(34.,zoom)
                camera_update()
        elif e.button_index==MOUSE_BUTTON_LEFT: action(name)
        return
    if pause or m.winner or hud.covered(mouse): return
    var id=choose_unit(mouse)
    var enemy=id if id and units[id].team==2 else 0
    match e.button_index:
        MOUSE_BUTTON_LEFT:
            if mode==Gear.CAST: cast_at(world(mouse),id)
            elif mode or (enemy and picked): order(world(mouse),enemy)
            elif player(id) and e.double_click:
                for i in pages.size():
                    if units[id].kind in pages[i]: page=i
                select_all(true,units[id].kind)
            else:
                dragging=true
                origin=mouse
        MOUSE_BUTTON_RIGHT:
            dragging=false
            order(world(mouse),enemy)
        MOUSE_BUTTON_WHEEL_DOWN,MOUSE_BUTTON_WHEEL_UP:
            var old=world(mouse)
            zoom=clamp(zoom*(1.13 if e.button_index==MOUSE_BUTTON_WHEEL_DOWN else .885),19.,FULL)
            camera_update()
            focus+=old-world(mouse)
            camera_update()

func past_mouse(e):
    return e.position-e.relative

func _process(dt):
    if editor.opened:
        editor.tick(dt)
        hud.queue_redraw()
        return
    if not pause:
        elapsed+=dt
        message_left-=dt
        if board: board.animate(elapsed,int(m.held))
        else: island.animate(elapsed,int(m.held))
        if active and not m.winner:
            phase+=minf(dt,.25)
            while phase>=.1 and not m.winner:
                phase-=.1
                sync(STEP)
        for u in units.values(): u.animate(dt,phase*10,u.uid in picked)
        for fx in spells: fx[3]+=dt
        spells=spells.filter(func(f):return f[3]<.66)
        for f in flights:
            var target=units.get(f[5])
            if target and target.serial==f[6]:
                f[1]=target.position+Vector3.UP*(.6 if target.kind else 1.6)
            elif m.tick-f[8]<f[4]:
                f[3]=100.
                continue
            if f[4] and f[3]<f[4]*.1: f[3]=(m.tick-f[8])*.1+phase
            else: f[3]+=dt
        flights=flights.filter(func(f): return f[3]<f[4]*.1+.29)
        for fx in effects: fx[3]+=dt
        effects=effects.filter(func(f):return f[3]<[.24,.65,.52][f[1]])
        for q in pulses: q[1]+=dt
        pulses=pulses.filter(func(q):return q[1]<.82)
        var scroll=Input.get_vector("ui_left","ui_right","ui_up","ui_down")
        if scroll:
            focus+=scroll*(dt*zoom*.74)
            camera_update()
        hover=choose_unit(mouse) if not hud.covered(mouse) else 0
    hud.queue_redraw()

# A bounded, reproducible exported-game smoke test. Only activated by the command line.
func smoke():
    audio.mute=true
    await get_tree().process_frame
    if units.size()!=11 or picked.size()!=5:
        get_tree().quit(10)
        return
    if not units[10].airborne or units[10].position.y<3:
        get_tree().quit(14)
        return
    action("kestrel")
    order(Vector2.ZERO)
    for i in 100: sync(STEP)
    if m.held!=1 or m.pop!=6:
        get_tree().quit(11)
        return
    for i in 160:
        if not i%5:
            select_all(false)
            if m.gold>=rules.cost[1]: sync(TRAIN,1)
            order(Vector2(17.6,0))
        for j in 10: sync(STEP)
        if m.winner: break
    if m.winner!=1 or not m.kills:
        get_tree().quit(12)
        return
    restart()
    if active or m.tick or units.size()!=11:
        get_tree().quit(13)
        return
    print("BREAKWATER PASS: flight, production, capture, combat, victory, restart")
    get_tree().quit(0)
