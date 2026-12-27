extends SceneTree
## Exercise real draft files, Godot viewport commands and the native editor-to-battle handoff.
const Map=preload("res://map_data.gd")
var game
var failures=0
func _initialize(): run.call_deferred()
func check(ok,txt):
    if not ok:
        failures+=1
        push_error(txt)
func key(k,ctrl=false,shift=false):
    var e=InputEventKey.new()
    e.keycode=k
    e.ctrl_pressed=ctrl
    e.shift_pressed=shift
    e.pressed=true
    root.push_input(e,true)
func click(p,to=null,button=MOUSE_BUTTON_LEFT,shift=false):
    for down in [true,false]:
        var e=InputEventMouseButton.new()
        e.pressed=down
        e.shift_pressed=shift
        e.button_index=button
        e.position=p if down or to==null else to
        root.push_input(e,true)
        if down and to!=null:
            var drag=InputEventMouseMotion.new()
            drag.position=to
            root.push_input(drag,true)
func run():
    var d=Map.create(true)
    check(Map.issue(d).is_empty(),"Template is playable")
    var plain=Map.create(false)
    check(Map.issue(plain).is_empty(),"New field is playable")
    var path="user://test-%d.bwmap"%OS.get_process_id()
    check(Map.save_map(path,d)=="","Write a portable map")
    check(Map.read_map(path).data==d,"Unmodified terrain and roster round trip")
    check(Map.save_map(path,plain)=="" and Map.read_map(path).data==plain,"Overwrite an existing map")
    var bad=d.duplicate(true)
    bad.tiles[6][5]=0
    var unit=bad.units[0]
    bad.tiles[unit[3]][unit[2]]=0
    check(not Map.issue(bad).is_empty(),"Water below core is flagged")
    var out=FileAccess.open(path,FileAccess.WRITE)
    out.store_string('{"version":37,"tiles":[]}')
    out.close()
    check(Map.read_map(path).has("error"),"Reject foreign schema")
    for what in ["tile","prop","team","unit","value","size"]:
        var obj=JSON.parse_string(Map.encode(d))
        match what:
            "tile": obj.terrain[0]="x".repeat(Map.W)
            "prop": obj.decoration[0]="5".repeat(Map.W)
            "team": obj.units[2][1]=1
            "unit": obj.units[0][0]=6
            "value": obj.units[0][2]=.5
            "size": obj.units.resize(32)
        out=FileAccess.open(path,FileAccess.WRITE)
        out.store_string(JSON.stringify(obj))
        out.close()
        check(Map.read_map(path).has("error"),"Reject invalid "+what)
    game=load("res://match.tscn").instantiate()
    game.catalog.save_path="user://test-world-%d.json"%OS.get_process_id()
    root.add_child(game)
    game.set_process(false)
    game._process(.01)
    for i in 2: await process_frame
    key(KEY_F3)
    var ed=game.editor
    for i in 2: await process_frame
    check(ed.opened and game.pause,"Editor pauses active skirmish")
    var initial=ed.doc.duplicate(true)
    click(game.hud.boxes.tile2.get_center())
    check(ed.tile==2,"Choose sand")
    ed.radius=0
    click(game.screen(Map.point(Vector2i(14,5))),game.screen(Map.point(Vector2i(18,5))))
    for x in range(14,19): check(ed.doc.tiles[5][x]==2,"Drag has no holes")
    check(ed.undo_stack.size()==1,"History stores whole strokes")
    key(KEY_Z,true)
    check(ed.doc==initial,"Undo restores previous brushwork")
    key(KEY_Y,true)
    check(ed.doc.tiles[5][17]==2,"Redo")
    ed.act("units")
    ed.act("team2")
    ed.act("unit3")
    click(game.screen(Map.point(Vector2i(26,16))))
    check(ed.doc.units.back()==[3,2,26,16],"Place opponent aircraft")
    ed.save_to(path)
    check(not ed.dirty(),"Save clears edited indicator")
    var saved=ed.doc.duplicate(true)
    ed.act("undo")
    check(ed.dirty(),"Change tracking survives save")
    ed.load_from(path)
    check(ed.doc==saved,"Reopen map")
    ed.load_from(path+".absent")
    check(ed.doc==saved,"Failed load leaves draft alone")
    var saved_zoom=game.cam.size
    key(KEY_F5)
    check(not ed.opened and game.active_map==saved and not game.pause,"Test whole map")
    check(game.units.size()==saved.units.size()-1,"Use edited roster")
    var red=game.units[game.units.size()]
    check(red.team==2 and red.airborne and absf(red.position.x-4.5)<.1,"Test placement matches preview")
    game.order(Vector2.ZERO)
    for i in 6: game._process(.1)
    check(game.m.tick>=5,"Native match is running")
    key(KEY_F3)
    for i in 2: await process_frame
    check(ed.opened and ed.doc==saved and game.cam.size==saved_zoom,"Return to intact draft")
    ed.act("terrain")
    ed.act("tile0")
    var h=ed.doc.units[0]
    click(game.screen(Map.point(Vector2i(h[2],h[3]))))
    key(KEY_F5)
    check(ed.opened and game.m.tick>=5,"Bad map cannot replace a match")
    key(KEY_Z,true)
    key(KEY_F5)
    check(not ed.opened and game.m.tick==0,"Replay after fix")
    game.restart()
    check(game.active_map==saved and game.units.size()==saved.units.size()-1,"Restart preserves tested scenario")
    key(KEY_F3)
    for i in 2: await process_frame
    ed.act("new")
    ed.act("terrain")
    ed.act("tile2")
    ed.act("bucket")
    click(game.screen(Map.point(Vector2i(2,3))))
    check(ed.doc.tiles[1][1]==2 and ed.doc.tiles[21][43]==2,"Fill connected grass")
    ed.act("new")
    check(ed.pending=="new" and ed.doc.tiles[1][1]==2,"Protect unsaved edits")
    key(KEY_ESCAPE)
    check(not ed.pending and ed.dirty(),"Cancel discard")
    ed.act("new")
    ed.act("discard")
    ed.act("bucket")
    ed.act("mirror")
    ed.act("decor")
    ed.act("prop2")
    var point=game.screen(Map.point(Vector2i(15,6)))
    click(point)
    check(ed.doc.props[6][15]==2 and ed.doc.props[6][28]==2,"Mirrored crystals")
    click(point,null,MOUSE_BUTTON_RIGHT)
    check(ed.doc.props[6][15]==0 and ed.doc.props[6][28]==0,"Erase scenery in pairs")
    ed.act("units")
    ed.act("unit1")
    ed.act("team1")
    click(point)
    check(ed.doc.units.slice(-2)==[[1,1,15,6],[1,2,28,6]],"Mirror opposing factions")
    ed.act("mirror")
    click(point,game.screen(Map.point(Vector2i(17,7))),MOUSE_BUTTON_LEFT,true)
    check(ed.doc.units.size()==7 and ed.doc.units[5]==[1,1,17,7],"Shift-drag moves one unit")
    key(KEY_Z,true)
    check(ed.doc.units.size()==7 and ed.doc.units[5]==[1,1,15,6],"Undo movement")
    ed.act("unit4")
    click(game.screen(Map.point(Vector2i(22,15))))
    check(Map.relay(ed.doc)==Vector3(.5,0,4.5),"Move objective")
    ed.act("stock")
    check(not ed.opened and not game.active_map and game.units.size()==11,"Original match restored")
    game.catalog.set_choice(1,game.catalog.defaults[3],1.,0)
    key(KEY_F3)
    check(ed.pieces.get_child(2).get_child(0).definition.path.ends_with("Kestrel.m3"),"Reopen picks up changed models")
    ed.act("close")
    check(not game.pause,"Resume without applying an edit")
    DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
    if not failures: print("BREAKWATER PASS: world editor, map files, painting, units, undo, playtest, restart")
    quit(1 if failures else 0)
