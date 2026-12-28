extends SceneTree
## Route mouse and keyboard events through the real editor and play the saved result.
const Map=preload("res://map_data.gd")
var errors=0
var game
var ed
var ui
var path="user://trigger-editor-%d.bwmap"%OS.get_process_id()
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
    for i in 2: await process_frame
    key(KEY_F8)
    for i in 2: await process_frame
    if not ed.opened or not ed.get("triggers") or not ed.triggers.visible:
        push_error("F8 must open the trigger editor")
        quit(1)
        return
    ui=ed.triggers
    var original=ed.doc.duplicate(true)
    press("new")
    await process_frame
    write("name","Beacon")
    press("action0")
    await process_frame
    write("text","Take the relay")
    press("add_condition")
    press("any")
    press("add_action")
    ui.controls.op.item_selected.emit(4)
    await process_frame
    var picker=ui.controls.cell
    click(picker.global_position+Vector2(16.5,10.5)*picker.size.x/44.)
    check(ui.rules[0].actions[1].cell==456,"Click picks the map cell")
    press("duplicate")
    press("up")
    press("delete")
    check(ui.rules.size()==1 and ui.rules[0].name=="Beacon","Duplicate, reorder and delete")
    key(KEY_F8)
    check(ed.opened and not ui.visible and ed.dirty(),"Apply changes to the map")
    check(ed.doc.triggers[0].any and ed.doc.triggers[0].actions[0].text=="Take the relay","Edited fields persist")
    key(KEY_Z,true)
    check(ed.doc==original,"One undo reverts the whole trigger edit")
    key(KEY_Y,true)
    ed.save_to(path)
    var copy=Map.read_map(path)
    check(copy.get("data")==ed.doc,"Saved rules survive a full round trip")
    var bad=JSON.parse_string(Map.encode(ed.doc))
    bad.triggers[0].actions[1].cell=968
    Map.save_document(path,JSON.stringify(bad))
    check(Map.read_map(path).has("error"),"Reject an out-of-bounds cell")
    bad.triggers[0].actions[1].cell=12
    bad.triggers[0].actions[1].mobile=5
    Map.save_document(path,JSON.stringify(bad))
    check(Map.read_map(path).has("error"),"Reject a building as a reinforcement")
    bad.triggers[0].actions[1].mobile=1
    bad.triggers[0].conditions=[null]
    Map.save_document(path,JSON.stringify(bad))
    check(Map.read_map(path).has("error"),"Reject a malformed condition")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    ed.start_triggers()
    await process_frame
    check(ui.visible and ed.title=="First Light" and not ed.path,"Tutorial is a working copy")
    key(KEY_F5)
    check(game.active and not ed.opened and game.m.goal and not game.m.wave,"Start objective on the first frame")
    game.pause=true
    game._process(.25)
    check(game.m.tick==0,"Pause freezes the mission")
    game.pause=false
    for i in 40: game.sync(game.STEP)
    check(game.m.held==1 and game.m.flags==1 and game.m.pop==6 and game.briefing(),"Capture delivers the squad and a message")
    for i in 40: game.sync(game.STEP)
    key(KEY_F8)
    await process_frame
    check(ui.visible and ui.stats.has(1) and ui.stats[1][1]==1,"Review last test results")
    press("new")
    check(not ui.stats_visible(),"Draft hides obsolete results")
    key(KEY_ESCAPE)
    check(ui.ask.visible,"Prompt before discarding a draft")
    ui.ask.confirmed.emit()
    ui.ask.hide()
    ed.close()
    for i in 240: game.sync(game.STEP)
    check(game.m.winner==1 and game.m.ending and game.m.done,"Tutorial reaches scripted victory")
    game.restart()
    check(not game.m.winner and game.m.tick==0 and not game.m.flags and game.m.pop==4,"Restart clears all rule state")
    game.stock_match()
    check(not game.active and not game.m.goal and game.m.wave>0,"Stock game unaffected")
    if not errors: print("BREAKWATER PASS: F8 visual rules, map editing, playback, pause, results and restart")
    quit(1 if errors else 0)
