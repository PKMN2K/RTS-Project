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
    game.audio.mute=true
    ed=game.editor
    ui=ed.objects
    for i in 3: await process_frame
    key(KEY_F6)
    for i in 3: await process_frame
    if not ed.opened or not ui.visible:
        push_error("F6 must open the combat editor")
        quit(1)
        return
    ui=ed.objects.armory
    var original=ed.doc.duplicate(true)
    for i in 3: await process_frame
    press("item2")
    press("duplicate")
    write("name","Dawnfire")
    write("damage","71")
    write("velocity","11.5")
    if not ui.controls.has("projectile"):
        push_error("Missing projectile tuning")
        quit(1)
        return
    press("projectile")
    write("width","140")
    write("tail","75")
    write("curve","2.1")
    press("projectile")
    press("equip0")
    var gun=ui.selected
    check(ui.host.book[gun].damage==71 and ui.host.book[gun].velocity==1150,"Weapon controls")
    press("abilities")
    for i in 3: await process_frame
    press("item7")
    press("equip1")
    for i in 3: await process_frame
    press("item5")
    press("equip2")
    for i in 3: await process_frame
    press("item9")
    press("equip3")
    press("equip2")
    check(ui.host.types[1].slots==[7,9,5],"Swap occupied slots instead of losing the previous power")
    press("equip3")
    press("delete")
    check(ui.host.book.has(9) and ed.doc==original,"Protect references and isolate draft")
    check(ui.host.types[1].slots==[7,5,9],"Attach three powers")
    press("back")
    check(not ui.visible and ed.objects.visible,"Back to M3 inspector")
    key(KEY_F6)
    press("apply")
    check(not ed.objects.visible and ed.doc.types[1].weapon==gun,"Apply weapon")
    check(ed.undo_stack.size()==1,"Single undo")
    key(KEY_Z,true)
    check(ed.doc==original,"Undo assignments")
    key(KEY_Y,true)
    ed.save_to(path)
    ed.load_from(path)
    key(KEY_F5)
    for i in 3: await process_frame
    check(not ed.opened and game.roster[1].damage==71,"Native test, named weapon overrides local values")
    check(game.roster[1].width==140 and game.roster[1].tail==75 and game.roster[1].curve==210,"Projectile visuals saved and applied")
    check(game.hud.boxes.has("cast0"),"HUD ability buttons")
    key(KEY_Z)
    check(game.m.units[2][13]==95 and game.active,"Self-cast from keyboard")
    key(KEY_Z)
    check(game.m.units[2][12]==75,"Reject recast")
    key(KEY_X)
    check(game.mode==17,"Aim an area power")
    key(KEY_ESCAPE)
    check(not game.mode and not game.pause,"Escape cancels targeting")
    click(game.hud.boxes.cast1.get_center())
    click(game.screen(Vector3.ZERO))
    check(game.m.units[2][12]==75,"Empty cast costs nothing")
    key(KEY_F6)
    check(ui.visible and ui.host.book[gun].name=="Dawnfire","Return from playtest")
    ui.host.finish()
    ed.start_objects(true)
    for i in 4: await process_frame
    check(ui.visible and ui.selected==2 and ui.host.selected==6,"Stormwatch launcher and equipped fighter")
    press("test")
    for i in 3: await process_frame
    check(game.caster().kind==6 and game.units[3].spec.slots==[5,7,9],"Initial focus is Halcyon")
    key(KEY_X)
    key(KEY_Z)
    click(game.screen(Vector3(-1,0,2.5)))
    check(game.m.affected==((1<<10)|(1<<11)) and game.units[3].shield==95,"Stormwatch area lightning and shield")
    game._process(.11)
    check(game.flights.size() and game.spells.size()==2,"Projectile launches and cast animations")
    var start=game.units[9].goal.x
    key(KEY_C)
    check(game.units[9].goal.x>start and game.units[3].energy==25,"Push in running battle")
    click(game.screen(game.units[8].position+Vector3.UP*.45))
    check(game.picked==[8] and game.caster().structure,"Select Sentinel as a caster")
    key(KEY_X)
    click(game.screen(game.units[9].position+Vector3.UP*.45))
    check(game.units[9].frozen>0,"Building casts on a single target")
    game.restart()
    check(not game.flights and not game.spells and game.units[3].energy==100 and not game.units[3].shield,"Clear combat state on restart")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    if not errors: print("BREAKWATER PASS: armory UI, links, undo, save, playtest, targeting and energy")
    quit(int(errors>0))
