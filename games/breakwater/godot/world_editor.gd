extends Node
## Keep the editable document and history independent of the live simulation.
const Map=preload("res://map_data.gd")
const Board=preload("res://map_board.gd")
const CANVAS=Rect2(0,89,1033,593)
const FIT=61.
const HISTORY=64
var panel=preload("res://editor_panel.gd").new()
var game
var opened=false
var previous_pause=false
var doc={}
var path=""
var title="Twin Inlet"
var saved={}
var undo_stack=[]
var redo_stack=[]
var tab="terrain"
var tile=1
var radius=1
var prop=1
var kind=1
var palette_page=0
var objects
var triggers
var options=[]
const Obj=Map.Obj
var team=1
var grid=false
var paths=false
var mirror=false
var bucket=false
var board
var pieces
var zoom=FIT
var focus=Vector2.ZERO
var mouse=Vector2(-1,-1)
var cursor=Vector2i(-1,-1)
var panning=false
var last=Vector2i(-1,-1)
var prior={}
var erase=false
var moving=-1
var grab=Vector2i.ZERO
var pending=""
var note=""
var life=0.
var problem=""
var clock=0.
var dialog:FileDialog
var drop_path=""

func connect_to(g):
    game=g
    objects=preload("res://object_editor.gd").new()
    game.hud.add_child(objects)
    objects.link(self)
    triggers=preload("res://trigger_editor.gd").new()
    game.hud.add_child(triggers)
    triggers.link(self)
    get_tree().auto_accept_quit=false
    get_window().files_dropped.connect(dropped)

func _notification(what):
    if what==NOTIFICATION_WM_CLOSE_REQUEST and game:
        request_quit()

func request_quit():
    if triggers.visible and not triggers.apply_changes(): return
    if objects.visible and not objects.leave_for_quit(): return
    if not dirty():
        get_tree().quit()
        return
    if game.bay.opened: game.bay.close()
    if not opened: open()
    finish_stroke()
    pending="quit"

func dirty():
    return not doc.is_empty() and doc!=saved

func inform(msg):
    note=msg
    life=3.4

func open():
    if opened or game.bay.opened: return
    previous_pause=game.pause
    opened=true
    game.pause=true
    game.dragging=false
    game.panning=false
    game.mode=0
    game.show_field(false)
    if not board:
        board=Board.new()
        add_child(board)
        pieces=Node3D.new()
        add_child(pieces)
        install(Map.create(),"","Twin Inlet")
    else:
        # Model Bay can change an appearance while this preview is hidden.
        update_palette()
        show_units()
    board.show()
    pieces.show()
    cursor=Vector2i(-1,-1)
    mouse=Vector2(-1,-1)
    game.mouse=mouse
    camera()
    game.hud.queue_redraw()

func start_models():
    start_objects(true,true)

func start_triggers():
    start_objects(false,false,true)

func start_objects(combat=false,models=false,mission=false):
    open()
    var root=ProjectSettings.globalize_path("res://../examples") if OS.has_feature("editor") else OS.get_executable_path().get_base_dir()
    var sample_name="First Light" if mission else "Stormwatch" if combat else "Sunwing"
    var sample=Map.read_map(root.path_join(sample_name.replace(" ","-")+".bwmap"))
    if sample.has("error"):
        push_error(sample.error)
        inform(sample.error)
        return
    # Open an untitled working copy so Save never writes over the tutorial file by accident.
    install(sample.data,"",sample_name)
    kind=6 if doc.types.has(6) else 3
    act("triggers" if mission else "models" if models else "armory" if combat else "objects")

func close():
    finish_stroke()
    board.hide()
    pieces.hide()
    pending=""
    opened=false
    panning=false
    game.mouse=Vector2(-1,-1)
    game.pause=previous_pause
    game.show_field(true)
    game.hud.portraits_update()
    game.camera_update()
    game.hud.queue_redraw()

func play():
    finish_stroke()
    if problem:
        inform(problem)
        return
    if not game.test_map(doc):
        inform("The simulation rejected this map. Check the starting positions.")
        return
    previous_pause=false
    close()
    game.announce("Testing "+title+"    •    F3 returns to the editor")

func camera():
    var extent=Vector2(1,.63)*(FIT-zoom)*.42
    focus=focus.clamp(-extent,extent)
    var target=game.ground(focus)+Vector3(.121*zoom,0,0)
    game.cam.size=zoom
    game.cam.position=target+Vector3(0,54,32)
    game.cam.look_at(target)

func magnify(amount,anchor):
    var before=game.world(anchor)
    zoom=clampf(zoom*amount,17.,FIT)
    camera()
    focus+=before-game.world(anchor)
    camera()
    locate()

func tick(dt):
    if objects.visible or triggers.visible: return
    life=maxf(0,life-dt)
    clock+=dt
    board.animate(clock,0)
    if pending or (dialog and dialog.visible): return
    var scroll=Input.get_vector("ui_left","ui_right","ui_up","ui_down")
    if scroll:
        focus+=scroll*dt*zoom*.57
        camera()
        locate()

func install(data,file,name_text):
    doc=data
    title=name_text
    path=file
    saved=doc.duplicate(true)
    undo_stack.clear()
    redo_stack.clear()
    prior={}
    zoom=FIT
    focus=Vector2.ZERO
    camera()
    redraw_map()

# Keep the current brush in view when applying, undoing or reloading an object library.
func update_palette():
    options=[1,2,3,0,4,5]
    for k in Obj.keys(doc.types):
        if k>=Obj.FIRST: options.append(k)
    if kind not in options: kind=1
    palette_page=options.find(kind)/6
    game.hud.portraits_update(doc.types)

func import_types(types,chosen,placing,book):
    finish_stroke()
    if doc.types!=types or doc.book!=book:
        prior=doc.duplicate(true)
        doc.types=types
        doc.book=book
        finish_stroke()
        show_units()
    kind=chosen
    tab="units"
    update_palette()
    if placing: inform("Click the map to place "+doc.types[kind].name+".")
    game.hud.queue_redraw()

func redraw_map():
    update_palette()
    board.repaint(doc)
    show_units()
    problem=Map.issue(doc)

func show_units():
    for child in pieces.get_children(): child.free()
    board.beacon.position=Map.relay(doc)
    for u in doc.units:
        if u[0]==4: continue
        var spec=doc.types[u[0]]
        var actor=game.catalog.appearance(spec).instantiate(u[1])
        var anchor=Node3D.new()
        pieces.add_child(anchor)
        anchor.position=Map.point(Map.pos(u))
        anchor.position.y=spec.height*.01
        if u[1]==2 and spec.speed: anchor.rotation.y=PI
        anchor.add_child(actor)
        game.catalog.fit(actor,u[0],spec)
        actor.play(actor.action_clip("Stand"))

func save_to(file):
    finish_stroke()
    if file.get_extension().to_lower()!="bwmap": file+=".bwmap"
    var err=Map.save_map(file,doc)
    if err:
        inform(err)
        return
    path=file
    title=file.get_file().get_basename()
    saved=doc.duplicate(true)
    inform("Saved "+file.get_file())

func load_from(file):
    var result=Map.read_map(file)
    if result.has("error"):
        inform(result.error)
        return
    install(result.data,file,file.get_file().get_basename())
    inform("Opened "+file.get_file())

func dropped(files):
    if triggers.visible or game.bay.opened or pending or (dialog and dialog.visible): return
    if objects.visible:
        objects.dropped(files)
        return
    for file in files:
        if file.get_extension().to_lower()=="bwmodel":
            open()
            act("models")
            objects.manager.dropped([file])
            return
        if file.get_extension().to_lower()=="bwobject":
            open()
            act("objects")
            objects.load_type(file)
            return
        if file.get_extension().to_lower()=="bwmap":
            open()
            drop_path=file
            act("drop")
            return

func browse(writing):
    if not dialog:
        dialog=FileDialog.new()
        dialog.access=FileDialog.ACCESS_FILESYSTEM
        dialog.filters=PackedStringArray(["*.bwmap ; Breakwater map"])
        dialog.file_selected.connect(func(file):
            if dialog.file_mode==FileDialog.FILE_MODE_SAVE_FILE: save_to(file)
            else: load_from(file))
        add_child(dialog)
    dialog.file_mode=FileDialog.FILE_MODE_SAVE_FILE if writing else FileDialog.FILE_MODE_OPEN_FILE
    dialog.title="Save map as" if writing else "Open map"
    var folder=OS.get_system_dir(OS.SYSTEM_DIR_DOCUMENTS)
    if not DirAccess.dir_exists_absolute(folder): folder=OS.get_user_data_dir()
    dialog.current_dir=path.get_base_dir() if path else folder
    dialog.current_file=title+".bwmap" if writing else ""
    dialog.popup_centered_ratio(.74)

func history(reverse):
    finish_stroke()
    var src=redo_stack if reverse else undo_stack
    var dst=undo_stack if reverse else redo_stack
    if not src: return
    dst.append(doc)
    doc=src.pop_back()
    redraw_map()
    life=0

func finish_stroke():
    if moving>=0:
        moving=-1
    if not prior: return
    if prior!=doc:
        undo_stack.append(prior)
        if undo_stack.size()>HISTORY: undo_stack.pop_front()
        redo_stack.clear()
    prior={}
    last=Vector2i(-1,-1)
    problem=Map.issue(doc)

func act(id,confirmed=false):
    finish_stroke()
    life=0.
    if id=="cancel":
        pending=""
        return
    if id=="discard":
        var after=pending
        pending=""
        act(after,true)
        return
    if not confirmed and id in ["new","sample","open","drop","quit"] and dirty():
        pending=id
        return
    match id:
        "new": install(Map.create(false),"","New field")
        "sample": install(Map.create(),"","Twin Inlet")
        "open": browse(false)
        "drop": load_from(drop_path)
        "save":
            if path: save_to(path)
            else: browse(true)
        "save_as": browse(true)
        "undo": history(false)
        "redo": history(true)
        "play": play()
        "close": close()
        "quit": get_tree().quit()
        "stock":
            close()
            game.stock_match()
        "triggers":
            panning=false
            triggers.begin()
        "objects","objects_inline","armory","models":
            panning=false
            objects.begin(kind if kind!=4 else 1)
            if id=="armory": objects.armory.begin()
            if id=="models": objects.manager.begin()
        "next_units","prev_units":
            palette_page=posmod(palette_page+(1 if id=="next_units" else -1),ceili(options.size()/6.))
        "terrain","units","decor": tab=id
        "grid": grid=not grid
        "paths": paths=not paths
        "mirror": mirror=not mirror
        "bucket": bucket=not bucket
        "in": magnify(.84,Vector2(518,384))
        "out": magnify(1./.84,Vector2(518,384))
        "fit":
            focus=Vector2.ZERO
            zoom=FIT
            camera()
        _:
            if id.begins_with("tile"): tile=int(id.right(1))
            elif id.begins_with("prop"): prop=int(id.right(1))
            elif id.begins_with("unit"): kind=int(id.trim_prefix("unit"))
            elif id.begins_with("team"): team=int(id.right(1))
            elif id.begins_with("size"):
                radius=int(id.right(1))
                bucket=false

func reflected(p): return Vector2i(Map.W-1-p.x,p.y)
func locate():
    cursor=Map.cell(game.world(mouse)) if CANVAS.has_point(mouse) else Vector2i(-1,-1)

func assign(p):
    if doc.tiles[p.y][p.x]==tile: return
    doc.tiles[p.y][p.x]=tile
    if Map.blocked(tile): doc.props[p.y][p.x]=0

func flood(start):
    var source=doc.tiles[start.y][start.x]
    if source==tile: return
    var stack=[start]
    while stack:
        var p=stack.pop_back()
        if not Map.inside(p) or doc.tiles[p.y][p.x]!=source: continue
        assign(p)
        for dir in Board.DIRS: stack.append(p+dir)

func stamp(p):
    if not Map.inside(p): return
    if tab=="terrain":
        for y in range(maxi(0,p.y-radius),mini(Map.H,p.y+radius+1)):
            for x in range(maxi(0,p.x-radius),mini(Map.W,p.x+radius+1)):
                assign(Vector2i(x,y))
    elif tab=="decor" and not Map.blocked(doc.tiles[p.y][p.x]):
        doc.props[p.y][p.x]=0 if erase else prop

func nearest_piece(include_fixed):
    var best=-1
    var distance=1.6
    for i in doc.units.size():
        var u=doc.units[i]
        if not include_fixed and u[0] in [0,4]: continue
        var center=Map.point(Map.pos(u))
        var top=center+Vector3.UP*(Obj.height(doc,u[0])+(1.1 if Obj.footprint(doc,u[0])==2 else .48))
        var delta=minf(game.screen(top).distance_to(mouse),game.screen(center).distance_to(mouse))
        delta*=zoom/1366.
        if delta<distance:
            best=i
            distance=delta
    return best

func move_piece():
    var p=cursor+grab
    if not Map.inside(cursor) or not Map.inside(p): return
    var next=doc.duplicate(true)
    next.units[moving][2]=p.x
    next.units[moving][3]=p.y
    var conflict=Map.issue(next)
    if conflict and not problem:
        inform(conflict)
        return
    doc=next
    show_units()

func place(p,side):
    if not Map.inside(p): return
    if erase:
        var nearest=-1
        var dist=1.5
        for i in doc.units.size():
            var u=doc.units[i]
            if u[0] in [0,4]: continue
            var v=Map.pos(u)
            var diff=p.distance_to(v)
            if Obj.air(doc,u[0]): diff=minf(diff,p.distance_to(v-Vector2i(0,roundi(Obj.height(doc,u[0])*.59))))
            if diff<dist:
                nearest=i
                dist=diff
        if nearest>=0: doc.units.remove_at(nearest)
        else: inform("Cores and relay move when you place them again.")
        return
    var actual=0 if kind==4 else side
    var next=doc.duplicate(true)
    if kind in [0,4]:
        next.units=next.units.filter(func(u):return u[0]!=kind or u[1]!=actual)
    if next.units.size()>=31:
        inform("Remove a unit first.")
        return
    next.units.append([kind,actual,p.x,p.y])
    var conflict=Map.issue(next)
    if conflict and not problem:
        inform(conflict)
        return
    if kind not in [0,4] and next.units.filter(func(u):return u[1]==side and u[0]!=0).size()>Map.LIMIT:
        inform("Use at most 14 units per team.")
        return
    doc=next

func stroke():
    if not Map.inside(cursor) or cursor==last: return
    var targets=[cursor]
    if mirror and not (tab=="units" and kind==4): targets.append(reflected(cursor))
    if tab=="units":
        if erase:
            var nearest=nearest_piece(false)
            if nearest<0:
                inform("Right-click a unit. Shift-drag moves a core or relay.")
                return
            var at=Map.pos(doc.units[nearest])
            doc.units.remove_at(nearest)
            if mirror: place(reflected(at),3-team)
        else:
            place(cursor,team)
            if targets.size()==2 and doc!=prior:
                var first=doc
                place(targets[1],3-team)
                if doc==first: doc=prior.duplicate(true)
        show_units()
    elif tab=="terrain" and bucket:
        for c in targets: flood(c)
        board.repaint(doc)
    else:
        var start=last if Map.inside(last) else cursor
        var n=maxi(1,maxi(absi(cursor.x-start.x),absi(cursor.y-start.y)))
        for j in range(1,n+1):
            var p=Vector2i(Vector2(start).lerp(Vector2(cursor),float(j)/n).round())
            stamp(p)
            if mirror: stamp(reflected(p))
        var bounds=Rect2i(start,Vector2i.ONE).expand(cursor).grow(radius+1)
        if mirror: bounds=bounds.merge(Rect2i(reflected(start),Vector2i.ONE).expand(reflected(cursor)).grow(radius+1))
        board.repaint(doc,bounds)
    last=cursor
    problem=Map.issue(doc)

func handle(e):
    if objects.visible or triggers.visible: return
    if dialog and dialog.visible: return
    if e is InputEventKey and e.pressed and not e.echo:
        var k=e.keycode
        if pending:
            if k==KEY_ESCAPE: act("cancel")
            return
        if e.ctrl_pressed or e.meta_pressed:
            var commands={KEY_Z:"redo" if e.shift_pressed else "undo",KEY_Y:"redo",KEY_S:"save_as" if e.shift_pressed else "save",KEY_O:"open",KEY_N:"new"}
            if commands.has(k): act(commands[k])
        else:
            var commands={KEY_F3:"close",KEY_F4:"objects",KEY_F6:"armory",KEY_F7:"models",KEY_F8:"triggers",KEY_ESCAPE:"close",KEY_F5:"play",KEY_G:"grid",KEY_P:"paths",
                KEY_HOME:"fit",KEY_1:"terrain",KEY_2:"units",KEY_3:"decor",KEY_B:"bucket",KEY_M:"mirror"}
            if commands.has(k): act(commands[k])
        return
    if not (e is InputEventMouseMotion or e is InputEventMouseButton): return
    var old=mouse
    mouse=e.position
    game.mouse=mouse
    locate()
    if e is InputEventMouseMotion:
        if pending: return
        if panning:
            focus+=game.world(old)-game.world(mouse)
            camera()
            locate()
        elif prior and moving<0: stroke()
        return
    if not e.pressed:
        if e.button_index==MOUSE_BUTTON_MIDDLE: panning=false
        elif e.button_index in [MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT]:
            if moving>=0: move_piece()
            finish_stroke()
        return
    var id=game.hud.at(mouse)
    if pending and id not in ["cancel","discard"]: return
    if id and e.button_index==MOUSE_BUTTON_LEFT:
        act(id)
        if e.double_click and id.begins_with("unit") and id!="units" and kind!=4: act("objects")
        return
    if not CANVAS.has_point(mouse): return
    if e.button_index==MOUSE_BUTTON_MIDDLE:
        finish_stroke()
        panning=true
    elif e.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
        magnify(.88 if e.button_index==MOUSE_BUTTON_WHEEL_UP else 1./.88,mouse)
    elif e.button_index in [MOUSE_BUTTON_LEFT,MOUSE_BUTTON_RIGHT] and Map.inside(cursor):
        life=0.
        erase=e.button_index==MOUSE_BUTTON_RIGHT
        if erase and tab=="terrain":
            tile=doc.tiles[cursor.y][cursor.x]
            return
        if tab=="units" and e.double_click and not erase:
            var index=nearest_piece(true)
            if index>=0 and doc.units[index][0]!=4:
                kind=doc.units[index][0]
                act("objects")
                return
        prior=doc.duplicate(true)
        if tab=="units" and e.shift_pressed and not erase:
            moving=nearest_piece(true)
            if moving>=0: grab=Map.pos(doc.units[moving])-cursor
            else:
                inform("Shift-drag from an existing piece to move it.")
                finish_stroke()
            return
        stroke()
        if tab=="units" or (tab=="terrain" and bucket): finish_stroke()
