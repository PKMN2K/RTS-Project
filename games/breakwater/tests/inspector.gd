extends SceneTree
## Route mouse and keyboard events through the real editor and play the saved result.
const Map=preload("res://map_data.gd")
var errors=0
var game
var ed
var ui
var path="user://inspector-%d.bwmap"%OS.get_process_id()
func _initialize(): run.call_deferred()
func check(ok,msg):
    if not ok:
        errors+=1
        push_error(msg)

func key(code,ctrl=false):
    for down in [true,false]:
        var event=InputEventKey.new()
        event.pressed=down
        event.ctrl_pressed=ctrl
        event.keycode=code
        root.push_input(event,true)

func click(p):
    var event=InputEventMouseMotion.new()
    event.position=p
    root.push_input(event,true)
    for down in [true,false]:
        var mouse=InputEventMouseButton.new()
        mouse.pressed=down
        mouse.button_index=MOUSE_BUTTON_LEFT
        mouse.position=p
        root.push_input(mouse,true)

func press(id):
    if not ui.controls.has(id):
        check(false,"Missing inspector control "+id)
        return
    click(ui.controls[id].get_global_rect().get_center())

func write(id,text):
    press(id)
    var edit=ui.controls[id]
    check(edit.has_focus(),"Keyboard focus on "+id)
    edit.select_all()
    for i in text.length():
        var e=InputEventKey.new()
        e.pressed=true
        e.keycode=text.to_upper().unicode_at(i)
        e.unicode=text.unicode_at(i)
        root.push_input(e,true)
    key(KEY_ENTER)

func run():
    game=load("res://match.tscn").instantiate()
    game.catalog.save_path="user://bw-empty-%d.json"%OS.get_process_id()
    root.add_child(game)
    game.set_process(false)
    ed=game.editor
    ui=ed.objects
    for i in 3: await process_frame
    key(KEY_F4)
    for i in 3: await process_frame
    check(ui.visible and ed.opened and game.pause,"Open from match")
    var original=ed.doc.duplicate(true)
    press("filter2")
    check(ui.controls.has("item5") and not ui.controls.has("item1"),"Building filter")
    press("filter0")
    write("search","kest")
    for i in 2: await process_frame
    check(ui.controls.has("item3") and not ui.controls.has("item0"),"Search templates")
    press("item3")
    check(ui.selected==3 and ui.controls.has("height"),"Inspect aircraft")
    press("duplicate")
    for i in 4: await process_frame
    check(ui.selected==6 and ui.types[6].name!=ui.types[3].name,"Duplicate as independent ID")
    write("name","Solwing")
    write("hp","737")
    write("speed","8.75")
    write("cost","23")
    write("ticks","1.3")
    press("damage+")
    check(ui.types[6].hp==737 and ui.types[6].speed==875 and ui.types[6].damage==15,"Independent health speed and damage")
    check(ui.types[3].hp==100 and ed.doc==original,"Isolate pending edit")
    ed.dropped([game.catalog.folder.path_join("Breaker.m3")])
    press("scale+")
    press("turn")
    press("red")
    check(ui.preview.team==2 and ui.preview.actor.definition.triangles==864 and ui.types[6].turns==1,"Import, orient and preview an M3")
    check(game.hud.portraits.has(6),"New model has a live library thumbnail")
    var loaded=ui.types[6].model
    ed.dropped([path+".missing.m3"])
    check(ui.types[6].model==loaded,"Invalid import keeps good model")
    press("new_building")
    for i in 5: await process_frame
    check(ui.selected==7 and ui.controls.has("income") and not ui.controls.has("speed"),"Building fields")
    var row=ui.controls.item7.get_global_rect()
    check(ui.scroll.get_global_rect().encloses(row),"New building visible in scrolled library")
    write("name","Depot")
    write("income","4")
    ui.controls.assign.item_selected.emit(4)
    check(ui.types[6].producer==7,"Assign production through the building panel")
    press("delete")
    check(ui.types.has(7),"Prevent removal of a producer still in use")
    press("place")
    for i in 3: await process_frame
    check(not ui.visible and ed.kind==7 and ed.tab=="units" and ed.undo_stack.size()==1,"Commit one change and select brush")
    key(KEY_Z,true)
    check(ed.doc==original,"Undo entire object edit")
    key(KEY_Y,true)
    check(ed.doc.types[7].name=="Depot","Restore editor transaction")
    ed.act("unit7")
    click(game.screen(Map.point(Vector2i(9,16))))
    ed.act("unit6")
    click(game.screen(Map.point(Vector2i(10,5))))
    check(ed.doc.units.size()==original.units.size()+2 and not ed.problem,"Place custom types")
    ed.save_to(path)
    ed.load_from(path)
    key(KEY_F5)
    for i in 3: await process_frame
    check(not ed.opened and game.units.size()==12 and game.m.income==8,"Reopen and play custom roster")
    var plane=game.units[12]
    check(plane.kind==6 and plane.max_hp==737 and plane.airborne and plane.actor.definition.triangles==864,"Imported model in match")
    check(plane.spec.scale==105 and is_equal_approx(plane.actor.rotation.y,PI/2),"Model scale and rotation survive save")
    check(game.units[11].structure and 11 not in game.picked and 12 in game.picked,"Stationary buildings excluded from group commands")
    key(KEY_TAB)
    game._process(.01)
    for i in 3: await process_frame
    check(game.page==1 and game.hud.boxes.has("train_6"),"Custom unit production page")
    if game.hud.boxes.has("train_6"): click(game.hud.boxes.train_6.get_center())
    check(game.m.gold==137 and game.m.left==13,"Edited cost and training time")
    for i in 14: game._process(.1)
    check(game.units.size()==13 and game.units[13].kind==6 and game.units[13].hp==737,"Train a duplicate from custom building")
    key(KEY_F4)
    for i in 2: await process_frame
    write("name","Core")
    press("done")
    check(ui.visible,"Reject duplicate names without closing")
    write("name","Ion")
    press("cancel")
    check(ui.ask.visible,"Confirm discarded changes")
    ui.ask.hide()
    ui.ask.confirmed.emit()
    check(ed.doc.types[6].name=="Solwing" and not ed.dirty(),"Cancel preserves saved roster")
    ed.act("objects")
    for i in 2: await process_frame
    var exported=path+".bwobject"
    ui.save_type(exported)
    press("copy")
    press("done")
    ed.act("new")
    ed.act("objects")
    for i in 2: await process_frame
    press("paste")
    check(ui.types[ui.selected].name=="Solwing" and ui.types[ui.types[ui.selected].producer].name=="Depot","Paste across maps with producer")
    check(ui.types[ui.selected].model.triangles==864,"Paste includes imported asset")
    ui.finish()
    ed.act("objects")
    ui.load_type(exported)
    check(ui.types[ui.selected].name=="Solwing" and ui.types[ui.selected].model.images.size()==4,"Open portable file with textures")
    check(ui.types[ui.types[ui.selected].producer].name=="Depot","Export preserves factory")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(exported))
    ui.finish()
    var example=ProjectSettings.globalize_path("res://../examples/Sunwing.bwobject")
    ed.dropped([example])
    check(ui.visible and ui.types.size()==7,"Drop a shared file onto the map")
    if ui.visible:
        var example_unit=ui.types[ui.selected]
        check(example_unit.model.triangles==624 and ui.types[example_unit.producer].model.triangles==1220,"Original MD34 samples")
        ui.finish()
    ed.act("stock")
    check(game.roster.size()==5 and game.m.income==4 and game.rules.cost[3]==95,"Restore island values")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    if not errors: print("BREAKWATER PASS: inspector controls, types, M3 preview, building production and playtest")
    quit(1 if errors else 0)
