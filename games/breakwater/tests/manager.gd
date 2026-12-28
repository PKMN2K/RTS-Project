extends SceneTree
## Exercise manager, map history and gameplay with the same events the window receives.
var game
var ui
var errors=0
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

func select(id,index):
    var b=ui.controls[id]
    b.select(index)
    b.item_selected.emit(index)

func run():
    game=load("res://match.tscn").instantiate()
    game.catalog.save_path="user://test-empty-%d.json"%OS.get_process_id()
    root.add_child(game)
    game.set_process(false)
    game.audio.mute=true
    var ed=game.editor
    var host=ed.objects
    for i in 3: await process_frame
    key(KEY_F7)
    for i in 3: await process_frame
    if not ed.opened or not host.visible or not host.get("manager"):
        push_error("F7 should open the map model manager")
        quit(1)
        return
    ui=host.manager
    check(ui.visible and not host.armory.visible,"Manager in focus")
    key(KEY_ESCAPE)
    check(not host.visible,"Unedited manager closes immediately")
    ed.start_models()
    for i in 4: await process_frame
    var before=ed.doc.duplicate(true)
    var ship=game.catalog.defaults[3]
    check(ui.visible and host.selected==6 and ui.asset()==ship and ui.links()==[3,6],"Launch with shared aircraft")
    check(ui.controls.has("layer0") and ui.controls.has("layer3"),"Texture list")
    press("layer1")
    check(ui.layer=="kestrel_normal.dds","Bound normal layer")
    press("layer0")
    press("alpha")
    check(ui.alpha,"Alpha channel viewer")
    press("alpha")
    press("inspect")
    if not ui.get("sheet"):
        push_error("Missing magnified DDS view")
        quit(1)
        return
    check(ui.sheet.visible and ui.sheet.texture==ship.images[ui.layer],"Enlarge active DDS")
    check(not ui.controls.tools.get_global_rect().intersects(ui.sheet.get_global_rect()),"Texture tools must not cover DDS pixels")
    check(ui.sheet.edges.size()>0 and ui.sheet.used.size.y<.45,"UVs reference only the palette strip")
    press("focus")
    check(ui.sheet.zoom>1,"Zoom to used pixels")
    press("uv")
    check(not ui.sheet.overlay,"Toggle UV overlay")
    press("alpha")
    check(ui.sheet.visible and ui.sheet.image.material.get_shader_parameter("alpha_channel"),"Inspect alpha on enlarged texture")
    key(KEY_ESCAPE)
    check(not ui.sheet.visible and ui.visible,"Escape leaves only the texture")
    check(ui.controls.scrub.get_theme_stylebox("slider").get_minimum_size().y>=4,"Visible animation slider")
    press("red")
    ui.preview.heading=PI
    ui.preview.pitch=.55
    ui.preview._process(0.)
    check(ui.preview.pivot.transform.basis.y.z>.35,"Auto-spin should keep the same overhead angle")
    ui.home()
    check(ui.preview.team==2,"Red paint")
    press("pause")
    ui.controls.scrub.value=44.
    check(ui.preview.paused and ui.preview.actor.player.current_animation_position>0,"Seek through real clip")
    press("pause")
    var dir=game.catalog.folder
    ed.dropped([dir.path_join("Breaker_Diffuse.dds")])
    var first=ui.asset()
    check(first!=ship and first.pack["kestrel_diffuse.dds"]==FileAccess.get_file_as_bytes(dir.path_join("Breaker_Diffuse.dds")),"Drop DDS on one type")
    check(game.catalog.appearance(host.types[3])==ship and ui.links()==[6],"Independent edit")
    ed.dropped(["user://does-not-exist.dds"])
    check(ui.asset()==first,"Broken texture leaves good model in place")
    press("restore")
    check(ui.asset()==ship and host.types==before.types,"Restore assignment")
    press("all")
    press("finish2")
    var both=ui.asset()
    check(both.paint==2 and both==host.types[3].model and ui.links()==[3,6],"Edit all users")
    check(game.catalog.defaults[3].paint==0 and ed.doc==before,"Never change stock or committed map")
    press("motion")
    var idx=ui.preview.labels.find("Attack")+1
    select("routeX",idx)
    check(ui.asset().routes.X=="Attack" and ui.preview.actor.current=="Attack","Map a spell to a non-spell clip")
    check(host.types[3].model==ui.asset(),"Shared clip choice")
    var model=ui.asset()
    press("back")
    check(not ui.visible and host.visible and host.preview.model==model,"F4 receives assignment")
    key(KEY_F6)
    key(KEY_F7)
    check(ui.visible and not host.armory.visible and ui.asset()==model,"Switch inspectors without applying")
    press("apply")
    check(not host.visible and ed.undo_stack.size()==1 and ed.doc.types[6].model==model,"One transaction")
    key(KEY_Z,true)
    check(ed.doc==before,"Undo full model transaction")
    key(KEY_Y,true)
    var path="user://test-hangar-%d.bwmap"%OS.get_process_id()
    ed.save_to(path)
    ed.load_from(path)
    key(KEY_F5)
    for i in 3: await process_frame
    check(game.units[3].actor.definition.paint==2 and game.units[3].kind==6,"In-game appearance")
    key(KEY_X)
    check(game.units[3].actor.current=="Attack" and game.units[3].shield==95,"Accepted cast plays bound clip")
    key(KEY_F7)
    for i in 3: await process_frame
    check(ui.visible and ui.asset().paint==2,"Return from playtest")
    press("copy")
    press("item1")
    press("paste")
    check(ui.asset().paint==2 and host.types[1].model==host.types[6].model,"Reuse model on another type")
    press("item3")
    press("finish4")
    check(ui.asset().paint==4 and host.types[1].model.paint==2,"Branch a linked variant")
    key(KEY_ESCAPE)
    check(host.ask.visible,"Protect pending changes")
    host.ask.confirmed.emit()
    host.ask.hide()
    check(not host.visible and ed.doc.types[6].model.paint==2,"Cancel restores all")
    var example=ProjectSettings.globalize_path("res://../examples/Copperwing.bwmodel")
    ed.dropped([example])
    check(ui.visible and ui.asset().paint==2 and ui.asset().triangles==624,"Drop the portable example on the map")
    check(ui.asset().routes.get("X")=="Attack","Example carries a custom clip")
    host.finish()
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    if not errors: print("BREAKWATER PASS: manager input, scoped DDS editing, animation preview, map history, live cast and cancel")
    quit(int(errors>0))
