extends SceneTree
## Exercise the normal viewport input route. Run after importing the project.
var game
var failures=0

func _initialize():
    run.call_deferred()

func check(ok,description):
    if not ok:
        failures+=1
        push_error(description)

func key(code):
    for down in [true,false]:
        var event=InputEventKey.new()
        event.pressed=down
        event.keycode=code
        root.push_input(event,true)

func click(where,button=MOUSE_BUTTON_LEFT,shift=false,end=null):
    for down in [true,false]:
        var event=InputEventMouseButton.new()
        event.position=where if down or end==null else end
        event.button_index=button
        event.pressed=down
        event.shift_pressed=shift
        root.push_input(event,true)

func run():
    game=load("res://match.tscn").instantiate()
    game.catalog.save_path="user://bw-controls-%d.json"%OS.get_process_id()
    root.add_child(game)
    game.set_process(false)
    game._process(.01)
    for i in 3: await process_frame
    key(KEY_V)
    check(game.audio.mute,"Mute")
    var a=game.screen(game.units[3].position+Vector3.UP*.45)
    var b=game.screen(game.units[5].position+Vector3.UP*.45)
    click(a)
    check(game.picked==[3],"Click selection")
    click(b,MOUSE_BUTTON_LEFT,true)
    check(game.picked==[3,5],"Add selection")
    click(a,MOUSE_BUTTON_LEFT,true)
    check(game.picked==[5],"Remove selection")
    click(a-Vector2(20,12),MOUSE_BUTTON_LEFT,false,b+Vector2(45,28))
    check(game.picked.size()==3,"Box selection")
    key(KEY_2)
    check(game.picked==[6],"Select heavies")
    var fighter=game.screen(game.units[10].position+Vector3.UP*.45)
    click(fighter)
    check(game.picked==[10],"Select the hovering model")
    var under=game.screen(Vector3(game.units[10].position.x,0,game.units[10].position.z))
    click(under-Vector2(15,15),MOUSE_BUTTON_LEFT,false,under+Vector2(15,15))
    check(10 not in game.picked,"A ground box does not select a ship by its shadow")
    key(KEY_2)
    click(game.screen(game.units[11].position+Vector3.UP*.45),MOUSE_BUTTON_RIGHT)
    check(game.m.result==5 and game.picked==[6] and not game.active,"Ground-only order rejected")
    key(KEY_F)
    check(game.picked.size()==5 and not game.active,"Select all without starting")
    click(Vector2(970,697))
    check(game.active and game.m.gold==100 and game.m.queue.size()==1,"Build button")
    key(KEY_BACKSPACE)
    check(game.m.gold==160 and game.m.queue.is_empty(),"Refund")
    click(Vector2(1084,696))
    check(game.m.gold==65 and game.m.queue.size()==1 and game.m.queue[0]==3,"Build aircraft from production card")
    key(KEY_BACKSPACE)
    key(KEY_E)
    check(game.m.gold==50 and game.m.queue.size()==1 and game.m.queue[0]==2,"Build heavy")
    key(KEY_M)
    check(game.mode==game.MOVE,"Move cursor")
    key(KEY_ESCAPE)
    check(not game.pause and not game.mode,"Cancel cursor")
    var center=game.screen(Vector3.ZERO)
    click(center,MOUSE_BUTTON_RIGHT)
    check(game.pulses.size()==1 and game.pulses.back()[2]==game.ADVANCE,"Ground order")
    for i in 100: game._process(.1)
    check(game.m.held==1 and game.m.pop==6,"Native relay and training")
    # At exactly one tick per rendered frame, a snapshot must still be visible one tick later.
    check(game.units[3].position.distance_to(game.units[3].goal)<.65,"Rendering fell behind simulation at 10 FPS")
    key(KEY_H)
    check(game.m.result==0,"Hold position")
    click(game.screen(game.units[2].position),MOUSE_BUTTON_RIGHT)
    check(game.pulses.back()[2]==game.TARGET,"Attack core")
    click(center,MOUSE_BUTTON_WHEEL_UP)
    check(game.zoom<game.FULL,"Scroll zoom")
    click(Vector2(190,684))
    check(game.focus.x>2 and game.zoom<=34,"Minimap navigation")
    key(KEY_HOME)
    check(game.zoom==game.FULL and game.focus==Vector2.ZERO,"Home")
    key(KEY_F1)
    var now=game.m.tick
    game._process(.2)
    check(game.pause and game.show_help and now==game.m.tick,"Field guide pauses the match")
    for i in 2: await process_frame
    click(Vector2(510,574))
    check(not game.pause,"Resume button")
    key(KEY_SPACE)
    key(KEY_R)
    check(not game.active and game.m.tick==0 and game.picked.size()==5,"Restart from pause")
    key(KEY_F2)
    for i in 2: await process_frame
    check(game.pause and game.bay.opened,"Open model viewer")
    click(Vector2(1085,225))
    check(game.bay.kind==3 and game.bay.model.path.ends_with("Kestrel.m3"),"Aircraft model slot")
    click(Vector2(898,225))
    click(Vector2(938,378))
    check(game.bay.model.path.ends_with("Kestrel.m3"),"Choose sample ship")
    key(KEY_ESCAPE)
    check(not game.pause and game.units[3].actor.definition.path.ends_with("Skiff.m3"),"Cancel leaves model alone")
    game.bay.dropped(["missing.m3"])
    check(not game.bay.valid and game.bay.status!="","Missing model rejected")
    game.bay.dropped([game.catalog.folder.path_join("Kestrel.m3")])
    key(KEY_RIGHT)
    check(game.bay.actor.current=="Walk","Animation selector")
    for i in 2: await process_frame
    click(Vector2(1180,457))
    click(Vector2(1120,512))
    click(Vector2(1090,656))
    check(not game.bay.opened and not game.pause and game.messages.contains("Kestrel.m3"),"Apply and confirm")
    check(game.units[3].actor.definition.path.ends_with("Kestrel.m3"),"Live model swap")
    check(game.units[3].actor.body.mesh==game.units[7].actor.body.mesh,"Shared mesh")
    check(game.units[3].actor.body.get_surface_override_material(0)!=game.units[7].actor.body.get_surface_override_material(0),"Team materials")
    check(game.m.tick==0 and game.m.gold==160 and game.picked.size()==5,"Model edits never advance or reset a match")
    var loaded=preload("res://catalog.gd").new()
    loaded.save_path=game.catalog.save_path
    check(loaded.start() and loaded.active[1].path.ends_with("Kestrel.m3"),"Reload choices")
    check(absf(loaded.profile.Skiff.scale-1.1)<.001 and loaded.profile.Skiff.turns==1,"Remember scale and facing")
    game.restart()
    check(game.units[3].actor.definition.path.ends_with("Kestrel.m3"),"Replacement applies to fresh units")
    key(KEY_F2)
    game.bay.act("default")
    game.bay.act("apply")
    check(game.units[3].actor.definition.path.ends_with("Skiff.m3"),"Restore default")
    for i in 2: await process_frame
    key(KEY_3)
    check(game.picked==[10],"Select aircraft")
    key(KEY_W)
    key(KEY_M)
    click(game.screen(Vector3(-5.5,0,-4)))
    for i in 50: game._process(.1)
    check(game.units.has(12) and game.units[12].airborne and game.units[12].position.y>3,"Trained unit takes flight")
    check(game.units[10].goal.distance_to(Vector3(-5.5,3.45,-4))<.4,"Fly over a boulder")
    click(Vector2(496,697))
    check(game.picked==[10,12],"Select aircraft from squad card")
    click(game.screen(game.units[11].position+Vector3.UP*.45),MOUSE_BUTTON_RIGHT)
    check(game.m.result==0 and game.pulses.back()[2]==game.TARGET,"Aircraft can target aircraft")
    check(game.pulses.back().size()>3 and game.pulses.back()[3]>3,"Focus marker appears on aircraft")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(game.catalog.save_path))
    if not failures: print("BREAKWATER PASS: controls, aircraft, camera, tick interpolation, menus and model swaps")
    quit(1 if failures else 0)
