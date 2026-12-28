extends "res://inspector_ui.gd"
## The open inspector owns a working copy. Apply transfers a single undoable transaction to the map.
const Obj=preload("res://objects.gd")
const Bay=preload("res://model_bay.gd")
const Preview=Rect2(937,151,390,215)
const UNITS=["All","Units","Buildings"]
const HELP="Edit a value or duplicate a template. Apply updates every copy of that type on this map."
const DETAIL={
    "hp":"Maximum health at deployment. Each copy starts fully repaired.",
    "armor":"Damage absorbed from each hit. A hit always inflicts at least half a point.",
    "speed":"Travel speed in map cells per second.",
    "height":"Height above terrain. Aircraft ignore water and cliffs and cannot capture the relay.",
    "damage":"Damage dealt by one shot before the target’s armor is applied.",
    "reach":"Maximum firing range in map cells, measured between centers.",
    "delay":"Seconds between shots. A lower value fires faster.",
    "cost":"Alloy spent when this unit is added to the production queue.",
    "ticks":"Time in seconds to train one unit. Buildings share one team queue.",
    "income":"Extra alloy each second for every surviving copy owned by the player.",
    "scale":"Visual size relative to this template. Collision uses the footprint."
}
var manager=preload("res://model_manager.gd").new()
var armory=preload("res://armory_editor.gd").new()
var ed
var catalog
var preview=Bay.new()
var list=VBoxContainer.new()
var scroll=ScrollContainer.new()
var search
var fields=Control.new()
var visual=Control.new()
var tabs=[]
var counter
var caption_bar
var picker
var transfer
var clipboard={}
var ask
var types={}
var book={}
var selected=1
var filter=0
var icon_labels={}

func link(editor):
    ed=editor
    catalog=ed.game.catalog
    theme_setup()
    hide()
    set_process_input(false)
    preview.game=ed.game
    add_child(preview)
    notice=caption(self,"",Rect2(42,700,1000,38),16,Dim)
    caption(self,"OBJECT EDITOR",Rect2(81,22,420,29),22,Text,true)
    caption_bar=caption(self,"",Rect2(82,46,432,26),15,Dim)
    button(self,"copy","Copy",Rect2(520,29,73,41),copy_type,"Copy this object for reuse on another map    Ctrl + C")
    var paste=button(self,"paste","Paste",Rect2(600,29,74,41),paste_type,"Paste an independent object    Ctrl + V")
    paste.disabled=true
    button(self,"import","Import type",Rect2(686,29,108,41),choose_file.bind(false),"Add a .bwobject file without replacing existing types")
    button(self,"export","Export type",Rect2(801,29,108,41),choose_file.bind(true),"Share this type, its production building and any imported M3 assets")
    button(self,"cancel","Cancel",Rect2(931,29,95,41),cancel,"Leave without applying these edits    Esc")
    button(self,"done","Apply",Rect2(1037,29,107,41),apply_changes.bind(false),"Apply as a single undoable map edit    F4")
    button(self,"place","Place on map",Rect2(1155,28,171,43),apply_changes.bind(true),"Apply and select your object for placement",false,true)
    button(self,"test","Playtest     F5",Rect2(1155,698,171,41),play,"Apply and start a fresh match")
    caption(self,"Library",Rect2(38,104,150,39),22,Text,true)
    counter=caption(self,"",Rect2(182,108,120,34),15,Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)
    search=entry(self,"search","",Rect2(37,154,266,38))
    search.placeholder_text="Search objects…"
    search.clear_button_enabled=true
    search.text_changed.connect(func(_s): refresh_list(false))
    for i in 3:
        tabs.append(button(self,"filter"+str(i),UNITS[i],Rect2(37+[0,71,159][i],203,[64,81,107][i],34),set_filter.bind(i)))
    scroll.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
    node(self,scroll,Rect2(37,246,271,361))
    list.size_flags_horizontal=SIZE_EXPAND_FILL
    scroll.add_child(list)
    button(self,"new_unit","+  Unit",Rect2(37,622,124,40),create_type.bind(1),"Start with a fresh Skiff template")
    button(self,"new_building","+  Building",Rect2(169,622,134,40),create_type.bind(5),"Start with a fresh Outpost template")
    node(self,fields,Rect2(336,94,567,588))
    node(self,visual,Rect2(916,94,432,588))
    fields.mouse_filter=MOUSE_FILTER_IGNORE
    visual.mouse_filter=MOUSE_FILTER_IGNORE
    ask=ConfirmationDialog.new()
    ask.title="Discard object edits?"
    ask.dialog_text="The map will keep its previous object definitions."
    ask.ok_button_text="Discard changes"
    ask.confirmed.connect(finish)
    add_child(armory)
    armory.setup(self)
    add_child(manager)
    manager.setup(self)
    add_child(ask)

func begin(k):
    types=ed.doc.types.duplicate(true)
    book=ed.doc.book.duplicate(true)
    filter=0
    search.clear()
    selected=k
    if not preview.view:
        preview.create_view()
        preview.view.size=Vector2i(780,430)
    preview.view.render_target_update_mode=SubViewport.UPDATE_ALWAYS
    preview.opened=true
    preview.team=ed.team
    show()
    set_process_input(true)
    display(k)
    report(HELP)

func finish():
    if armory.visible: armory.dismiss()
    if manager.visible: manager.dismiss()
    get_viewport().gui_release_focus()
    preview.opened=false
    preview.rotating=false
    preview.view.render_target_update_mode=SubViewport.UPDATE_DISABLED
    if preview.actor:
        preview.actor.queue_free()
        preview.actor=null
    preview.model=null
    set_process_input(false)
    hide()
    types={}
    book={}
    empty(fields)
    empty(visual)
    empty(list)
    if ed.doc.types: ed.game.hud.portraits_update(ed.doc.types)
    ed.cursor=Vector2i(-1,-1)
    ed.mouse=Vector2(-1,-1)
    ed.game.hud.queue_redraw()

func cancel():
    if ed.doc.types==types and ed.doc.book==book: finish()
    else: ask.popup_centered()

func leave_for_quit():
    if dialog_open(): return false
    if manager.visible: return manager.commit(false)
    return armory.commit(false) if armory.visible else apply_changes(false)

func apply_changes(placing):
    get_viewport().gui_release_focus()
    var err=Obj.problem(types,book)
    if not err: err=ed.Map.Triggers.problem(types,ed.doc.triggers,ed.doc.waves)
    if err:
        report(err,Red)
        return false
    ed.import_types(types,selected,placing,book)
    finish()
    return true

func play():
    if apply_changes(false): ed.play()

func _input(event):
    if not visible or armory.visible or manager.visible or dialog_open(): return
    if event is InputEventKey and event.pressed and not event.echo:
        match event.keycode:
            KEY_ESCAPE: cancel()
            KEY_F4: apply_changes(false)
            KEY_F5: play()
            KEY_F6: armory.begin()
            KEY_F7: manager.begin()
            KEY_F8:
                if apply_changes(false): ed.act("triggers")
            KEY_C,KEY_V:
                if not (event.ctrl_pressed or event.meta_pressed) or get_viewport().gui_get_focus_owner() is LineEdit: return
                if event.keycode==KEY_C: copy_type()
                else: paste_type()
            KEY_D:
                if not (event.ctrl_pressed or event.meta_pressed): return
                duplicate_current()
            KEY_F:
                if not (event.ctrl_pressed or event.meta_pressed): return
                search.grab_focus()
                search.select_all()
            KEY_S:
                if not (event.ctrl_pressed or event.meta_pressed): return
                if apply_changes(false): ed.act("save_as" if event.shift_pressed else "save")
            _: return
        get_viewport().set_input_as_handled()
    elif event is InputEventMouseButton and event.button_index==MOUSE_BUTTON_LEFT:
        preview.rotating=event.pressed and Preview.has_point(event.position)
        if event.pressed:
            var focus=get_viewport().gui_get_focus_owner()
            if focus is LineEdit and not focus.get_global_rect().has_point(event.position): focus.release_focus()
    elif event is InputEventMouseMotion and preview.rotating:
        preview.heading+=event.relative.x*.012
        preview.pitch=clampf(preview.pitch+event.relative.y*.008,-1.25,1.25)
        preview.facing=true
        controls.spin.text="Spin"

func _draw():
    draw_rect(Rect2(0,0,1366,768),Color("04111cec"))
    for r in [Rect2(17,15,1332,68),Rect2(17,94,306,588),Rect2(336,94,567,588),Rect2(916,94,433,588),Rect2(17,691,1332,57)]:
        draw_style_box(style(Card,Line,12),r)
    var center=Vector2(50,49)
    draw_circle(center,20,Color("14505a"))
    for i in 3:
        var p=center+Vector2(0,6*i-6)
        draw_polyline(PackedVector2Array([p+Vector2(-12,-4),p+Vector2(0,2),p+Vector2(12,-4)]),Mint,2.7,true)
    draw_style_box(style(Color("0a1e2d"),Line,8),Preview)
    for i in 13:
        var x=952+30*i
        draw_line(Vector2(x,153),Vector2(x,364),Color("142e40"),1)
    for j in 7:
        var y=168+30*j
        draw_line(Vector2(939,y),Vector2(1325,y),Color("142e40"),1)
    for r in [127.,147.]:
        var points=PackedVector2Array()
        for i in 81:
            var theta=i*TAU/80
            points.append(Vector2(1132,292)+Vector2(cos(theta)*r,sin(theta)*r*.32))
        draw_polyline(points,Color("275165"),1.35,true)

func set_filter(i):
    filter=i
    refresh_list(false)

func display(k):
    selected=k
    refresh_list(true)
    inspector()
    show_model()
    report(HELP)

func refresh_list(follow):
    empty(list)
    ed.game.hud.portraits_update(types)
    icon_labels.clear()
    for index in tabs.size(): skin_item(tabs[index],index==filter)
    var count=0
    var focus
    for custom in [false,true]:
        var heading=false
        for k in Obj.keys(types):
            var spec=types[k]
            if custom!=(k>=Obj.FIRST) or (filter and filter!=(2 if Obj.building(spec) else 1)): continue
            var family="Building" if Obj.building(spec) else "Air" if spec.height else "Ground"
            if search.text.strip_edges() and (spec.name+" "+family).findn(search.text.strip_edges())<0: continue
            if not heading:
                var title=caption(list,"CUSTOM" if custom else "STANDARD",Rect2(0,0,244,28),14,Gold if custom else Dim,true)
                title.custom_minimum_size.y=25
                heading=true
            var row=button(list,"item"+str(k),"",Rect2(0,0,246,39),display.bind(k),"Edit "+spec.name,k==selected)
            row.custom_minimum_size.y=39
            var p=ed.game.hud.portraits.get(k)
            if p:
                var portrait=TextureRect.new()
                portrait.texture=p
                portrait.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
                portrait.mouse_filter=MOUSE_FILTER_IGNORE
                node(row,portrait,Rect2(3,3,46,33))
            icon_labels[k]=caption(row,spec.name,Rect2(55,0,122,39),17,Mint if k==selected else Text,true)
            caption(row,family,Rect2(178,0,66,39),14,Dim,false,HORIZONTAL_ALIGNMENT_RIGHT)
            if k==selected: focus=row
            count+=1
    if not count: caption(list,"No matching objects",Rect2(0,0,245,35),16,Dim).custom_minimum_size.y=35
    if follow and focus: reveal.call_deferred(focus)
    counter.text="%d / %d types"%[types.size(),Obj.limit-1]
    headline()

func reveal(item):
    # Container sorting can span two frames. Earlier reveals used row positions from the previous list.
    await get_tree().process_frame
    await get_tree().process_frame
    if is_instance_valid(item) and item.is_inside_tree(): scroll.ensure_control_visible(item)

func headline():
    var n=ed.doc.units.filter(func(u):return u[0]==selected).size()
    caption_bar.text=ed.title.left(36)+"     /     %d placed on map"%n+("     •     Unapplied edits" if types!=ed.doc.types or book!=ed.doc.book else "")

func create_type(base):
    var src=Obj.templates[base].duplicate(true)
    src.name="New building" if Obj.building(src) else "New unit"
    insert(src)

func duplicate_current():
    get_viewport().gui_release_focus()
    insert(types[selected].duplicate(true))

func insert(src):
    var k=Obj.free_id(types)
    if k<0:
        report("This map already has 24 types. Remove an unused custom type first.",Red)
        return
    src.name=Obj.unique_name(types,src.name)
    types[k]=src
    search.clear()
    filter=0
    display(k)
    controls.name.grab_focus()
    controls.name.select_all()
    report("Give your new object a name, adjust the values and choose Place on map.",Mint)

func remove_type():
    if selected<Obj.FIRST: return
    var rule=ed.Map.Triggers.references(ed.doc.triggers,selected)
    if rule:
        report("Remove the reference in trigger “"+rule+"” first.",Red)
        return
    for u in ed.doc.units:
        if u[0]==selected:
            report("Remove all copies from the map before deleting this type.",Red)
            return
    for p in types.values():
        if p.producer==selected:
            report("Choose another training building for "+p.name+" first.",Red)
            return
    var base=types[selected].base
    types.erase(selected)
    filter=0
    search.clear()
    display(base)

func restore():
    var old=types[selected]
    var src=Obj.templates[old.base].duplicate(true)
    if selected>=Obj.FIRST: src.name=old.name
    elif not Obj.available(types,src.name,selected): src.name=old.name
    types[selected]=src
    display(selected)
    report("Restored template values. Use Cancel to leave the map unchanged.",Mint)

# The native schema supplies hard limits. Display distances in cells and timings in seconds.
func divisor(key):
    if key in ["height","speed","reach"]: return 100.
    if key in ["delay","ticks"]: return 10.
    return 1.

func bounds(key):
    if key=="scale": return [25,300]
    for f in Obj.fields:
        if f[0]==key:
            var minimum={"speed":25,"height":100,"ticks":1}.get(key,f[1])
            return [int(minimum),int(f[2])]
    return []

func show_number(key):
    var field=controls[key]
    field.text=String.num(types[selected][key]/divisor(key),2).trim_suffix(".0")
    var changed=types[selected][key]!=Obj.templates[types[selected].base][key]
    field.add_theme_color_override("font_color",Gold if changed else Text)
    headline()

func commit_number(key,delta=0):
    var field=controls[key]
    var raw=field.text.strip_edges().replace(",",".")
    var limits=bounds(key)
    var div=divisor(key)
    var v=raw.to_float()
    if not raw.is_valid_float() or not is_finite(v) or absf(v)>100000:
        report("Enter a number between %s and %s."%[limits[0]/div,limits[1]/div],Red)
    else:
        var amount=roundi(v*div)+delta
        var fixed=clampi(amount,limits[0],limits[1])
        types[selected][key]=fixed
        if amount!=fixed: report("Adjusted to the allowed range of %s to %s."%[limits[0]/div,limits[1]/div],Gold)
        if key=="scale":
            transform_preview()
            refresh_list(true)
    show_number(key)

func number(parent,key,title,x,y,w,step):
    var limits=bounds(key)
    var hint=DETAIL[key]+"   (%s – %s)"%[limits[0]/divisor(key),limits[1]/divisor(key)]
    caption(parent,title,Rect2(x,y,w,21),15,Dim,true)
    var e=entry(parent,key,"",Rect2(x+35,y+25,w-70,36),hint)
    e.alignment=HORIZONTAL_ALIGNMENT_CENTER
    e.max_length=9
    e.focus_exited.connect(func(): commit_number(key))
    button(parent,key+"-", "−",Rect2(x,y+25,32,36),commit_number.bind(key,-step),hint)
    button(parent,key+"+", "+",Rect2(x+w-32,y+25,32,36),commit_number.bind(key,step),hint)
    show_number(key)

func heading(text,y):
    caption(fields,text,Rect2(22,y,440,22),14,Mint,true)

func dropdown(key,title,labels,index,x,y,w,fn,hint=""):
    caption(fields,title,Rect2(x,y,w,21),15,Dim,true)
    choice(fields,key,labels,index,Rect2(x,y+25,w,36),fn,hint)

func rename_object(value):
    types[selected].name=value.strip_edges()
    if icon_labels.has(selected): icon_labels[selected].text=value
    headline()

func change_field(value,key):
    types[selected][key]=value
    refresh_list(true)
    inspector()
    if key=="footprint": transform_preview()

func movement(mode):
    var height=types[selected].height
    change_field((height if height else 345) if mode else 0,"height")

func assign_factory(index,ids):
    types[selected].producer=ids[index]
    headline()

func toggle_training(index,ids):
    if not index: return
    var p=types[ids[index-1]]
    p.producer=0 if p.producer==selected else selected
    inspector()
    headline()
    report(p.name+" now trains at "+types[p.producer].name+".",Mint)

func inspector():
    empty(fields)
    var p=types[selected]
    var building=Obj.building(p)
    caption(fields,"Building properties" if building else "Unit properties",Rect2(22,12,240,36),22,Text,true)
    button(fields,"duplicate","Duplicate",Rect2(282,13,103,35),duplicate_current,"Create an independent copy    Ctrl + D")
    button(fields,"reset","Reset",Rect2(393,13,69,35),restore,"Restore all fields from "+Obj.templates[p.base].name)
    var del=button(fields,"delete","Delete",Rect2(470,13,75,35),remove_type,"Only unused custom objects can be deleted")
    del.disabled=selected<Obj.FIRST
    caption(fields,"Name",Rect2(22,59,180,21),15,Dim,true)
    var name_field=entry(fields,"name",p.name,Rect2(22,84,523,37),"Use a unique name. Renaming keeps placed objects and production links.")
    name_field.max_length=Obj.NAME_LIMIT
    # Text changes are deferred. Commit synchronously on blur and ignore signals from a retired form.
    name_field.text_changed.connect(func(s):
        if controls.get("name")==name_field: rename_object(s))
    name_field.focus_exited.connect(func():
        if controls.get("name")==name_field: rename_object(name_field.text))
    number(fields,"hp","Health",22,135,164,10)
    number(fields,"armor","Armor",201,135,164,1)
    if building:
        dropdown("footprint","Footprint",["3 × 3","5 × 5"],p.footprint-1,381,135,164,
            func(i): change_field(i+1,"footprint"),"Walkable area needed for placement. Also changes collision and model size.")
    else:
        dropdown("movement","Movement",["Ground","Air"],int(p.height>0),381,135,164,movement,"Switch between ground movement and flight without changing the model.")
    button(fields,"armory","Weapons & abilities    F6",Rect2(22,207,232,36),armory.begin,"Edit projectiles and equip up to three abilities")
    var n=3-p.slots.count(0)
    if n: caption(fields,"%d / 3 powers"%n,Rect2(264,207,113,36),15,Mint,true)
    if p.weapon:
        var w=book[p.weapon]
        caption(fields,"Shared weapon",Rect2(381,207,164,36),15,Dim,true)
        caption(fields,w.name,Rect2(22,252,505,27),19,Mint,true)
        caption(fields,gun_info(w),Rect2(22,279,518,31),16,Text)
    else: local_weapon(p)
    if building: structure_fields(p)
    else: vehicle_fields(p)

func gun_info(w):
    return "%s    •    %s damage    •    %s range    •    %s s cooldown"%[Obj.TARGETS[w.targets],w.damage,Obj.Gear.value(w,"reach"),Obj.Gear.value(w,"delay")]

func local_weapon(p):
    choice(fields,"targets",Obj.TARGETS,p.targets,Rect2(381,207,164,36),func(i): change_field(i,"targets"),"Limit what the weapon can hit or disable it entirely")
    if p.targets:
        number(fields,"damage","Damage",22,246,164,1)
        number(fields,"reach","Range",201,246,164,25)
        number(fields,"delay","Cooldown (s)",381,246,164,1)
    else:
        caption(fields,"Unarmed objects cannot attack or return fire.",Rect2(22,256,518,39),17,Dim)

func vehicle_fields(p):
    heading("MOVEMENT",326)
    number(fields,"speed","Speed",22,355,164,25)
    if p.height:
        number(fields,"height","Flight height",201,355,164,25)
        caption(fields,"Flies over obstacles",Rect2(383,379,163,33),16,Dim)
    else:
        caption(fields,"Uses land and bridges. Can capture relays.",Rect2(205,377,345,40),16,Dim)
    heading("PRODUCTION",440)
    var ids=[-1]
    var labels=["Map only"]
    for k in Obj.keys(types):
        if Obj.building(types[k]):
            ids.append(k)
            labels.append(types[k].name)
    dropdown("producer","Trained at",labels,ids.find(p.producer),22,466,197,assign_factory.bind(ids),
        "Pick a production building. Map only disables training for this unit.")
    number(fields,"cost","Alloy cost",231,466,151,5)
    number(fields,"ticks","Train time (s)",394,466,151,5)
    caption(fields,"Gold numbers differ from the original template.",Rect2(22,541,516,29),15,Dim)

func structure_fields(p):
    heading("BUILDING",326)
    number(fields,"income","Alloy per second",22,355,164,1)
    caption(fields,"Victory objective" if selected==0 else "Supporting structure",Rect2(206,358,334,24),17,Text,true)
    var note="Losing this core ends the match." if selected==0 else "Stationary. Its loss does not end the match."
    caption(fields,note,Rect2(206,385,335,27),16,Dim)
    heading("PRODUCTION",440)
    var owned=[]
    var ids=[]
    var options=["Assign a unit…"]
    for k in Obj.keys(types):
        if not types[k].speed: continue
        var trained=types[k].producer==selected
        if trained: owned.append(types[k].name)
        if trained and not selected: continue
        ids.append(k)
        options.append(("Return to core    •    " if trained else "Train here    •    ")+types[k].name)
    caption(fields,"Trains",Rect2(22,467,242,22),15,Dim,true)
    var trains=caption(fields,", ".join(owned) if owned else "No units assigned",Rect2(22,491,265,39),17,Text)
    trains.tooltip_text=", ".join(owned)
    trains.mouse_filter=MOUSE_FILTER_PASS
    var assign=choice(fields,"assign",options,0,Rect2(298,491,247,37),toggle_training.bind(ids),
        "Each unit has one production building. Select a unit to change where it trains.")
    assign.disabled=ids.is_empty()
    caption(fields,"Place a copy for Blue to enable its production cards.",Rect2(22,541,514,29),15,Dim)

func transform_preview():
    var adj=catalog.adjustment(types[selected])
    preview.factor=adj[0]
    preview.turns=adj[1]
    preview.update_transform()
    headline()

func change_team(team):
    preview.team=team
    preview.rebuild()
    skin_item(controls.blue,team==1)
    skin_item(controls.red,team==2)

func play_clip(i):
    preview.clip_index=i
    preview.play_clip()

func turn_model():
    var p=types[selected]
    p.turns=(p.turns+1)%4
    preview.heading=0
    preview.facing=true
    controls.turn.text="Turn 90°    /    %d°"%(p.turns*90)
    controls.spin.text="Spin"
    transform_preview()
    refresh_list(true)

func toggle_spin():
    preview.facing=not preview.facing
    controls.spin.text="Spin" if preview.facing else "Pause"

func show_model():
    empty(visual)
    var p=types[selected]
    var adj=catalog.adjustment(p)
    preview.show_asset(catalog.appearance(p),adj[0],adj[1])
    caption(visual,"M3 preview",Rect2(21,10,198,38),22,Text,true)
    button(visual,"blue","Blue",Rect2(260,13,72,35),change_team.bind(1),"Preview blue team paint",preview.team==1)
    button(visual,"red","Red",Rect2(339,13,72,35),change_team.bind(2),"Preview red team paint",preview.team==2)
    var texture=TextureRect.new()
    texture.texture=preview.view.get_texture()
    texture.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
    texture.mouse_filter=MOUSE_FILTER_IGNORE
    node(visual,texture,Rect2(21,57,390,215))
    caption(visual,"Drag to rotate",Rect2(34,62,180,24),14,Dim)
    var model=preview.model
    var detail="%d triangles    /    %d bones    /    %d DDS"%[model.triangles,model.joints.size(),model.images.size()]
    caption(visual,detail,Rect2(21,278,390,25),15,Dim)
    var clips=preview.labels
    var clip=choice(visual,"clip",clips if clips else ["Static model"],preview.clip_index,Rect2(21,313,274,37),play_clip,"Preview a named animation")
    clip.disabled=clips.is_empty()
    button(visual,"spin","Pause",Rect2(304,313,107,37),toggle_spin,"Pause or resume preview rotation")
    caption(visual,"MODEL FILE",Rect2(21,367,260,22),14,Mint,true)
    var names=["Model Bay · "+catalog.NAMES[catalog.slot(p)]]
    for s in catalog.NAMES: names.append(s+".m3")
    var embedded=typeof(p.model)==TYPE_OBJECT
    if embedded: names.append(p.model.path.get_file())
    var index=names.size()-1 if embedded else p.model+1
    choice(visual,"preset",names,index,Rect2(21,396,246,38),preset,"Model Bay uses this device’s local choice. Named models use the shipped M3 files.")
    button(visual,"browse","Import M3…",Rect2(276,396,135,38),browse,"Choose an MD34 model or drop it here with the DDS files beside it.")
    number(visual,"scale","Scale (%)",21,453,186,5)
    caption(visual,"Facing",Rect2(221,453,192,21),15,Dim,true)
    button(visual,"turn","Turn 90°    /    %d°"%(p.turns*90),Rect2(221,478,190,36),turn_model,"Rotate the model in quarter turns")
    button(visual,"manager","Models & textures    F7",Rect2(21,533,253,36),manager.begin,"Edit textures, share models and assign animation clips")
    caption(visual,"Embedded" if embedded else "Local" if p.model<0 else "Built-in",Rect2(279,533,130,36),15,Mint if embedded else Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)

func preset(index):
    if index>=5: return
    types[selected].model=index-1
    refresh_list(true)
    show_model()

func browse():
    if not picker:
        picker=FileDialog.new()
        picker.title="Import an M3 model and its DDS textures"
        picker.access=FileDialog.ACCESS_FILESYSTEM
        picker.file_mode=FileDialog.FILE_MODE_OPEN_FILE
        picker.filters=PackedStringArray(["*.m3 ; MD34 models"])
        picker.current_dir=catalog.folder
        picker.file_selected.connect(import_model)
        add_child(picker)
    picker.popup_centered_ratio(.76)

func dropped(files):
    if dialog_open(): return
    if manager.visible:
        manager.dropped(files)
        return
    if armory.visible: armory.back()
    if files and files[0].get_extension().to_lower() in ["dds","bwmodel"]:
        manager.begin()
        manager.dropped(files)
        return
    for file in files:
        if file.get_extension().to_lower()=="bwobject":
            load_type(file)
            return
        if file.get_extension().to_lower()=="m3":
            import_model(file)
            return
    report("Drop a .m3 model. The referenced DDS files must be beside it.",Red)

func import_model(file):
    var model=Obj.Model.new()
    if file.get_extension().to_lower()!="m3" or not model.read_file(file,true):
        report("Import failed. "+(model.error if model.error else "Choose an MD34 model."),Red)
        return
    var p=types[selected]
    var prior=p.model
    p.model=model
    var err=Obj.problem(types,book)
    if err:
        p.model=prior
        report(err,Red)
        return
    refresh_list(true)
    show_model()
    report("Imported "+model.path+" with %d DDS textures. Save the map to keep a copy."%model.images.size(),Mint)

func dialog_open(): return ask.visible or manager.busy() or (picker and picker.visible) or (transfer and transfer.visible)

func copy_type():
    get_viewport().gui_release_focus()
    var err=Obj.problem(types,book)
    if err:
        report(err,Red)
        return
    clipboard=Obj.collect(types,selected,book)
    controls.paste.disabled=false
    report("Copied "+types[selected].name+". Paste here or open a different map first.",Mint)

func paste_type(subset={}):
    get_viewport().gui_release_focus()
    if not subset: subset=clipboard
    if not subset: return
    var result=Obj.merge(types,subset,book)
    if result.has("error"):
        report(result.error,Red)
        return
    types=result.types
    book=result.book
    filter=0
    search.clear()
    display(result.id)
    var producer=types[selected].producer
    report("Added "+types[selected].name+(". Place "+types[producer].name+" to train it." if producer>0 else "."),Mint)

func choose_file(writing):
    if not transfer:
        transfer=FileDialog.new()
        transfer.access=FileDialog.ACCESS_FILESYSTEM
        transfer.filters=PackedStringArray(["*.bwobject ; Breakwater object"])
        transfer.current_dir=ed.path.get_base_dir() if ed.path else OS.get_user_data_dir()
        transfer.file_selected.connect(func(path):
            if transfer.file_mode==FileDialog.FILE_MODE_SAVE_FILE: save_type(path)
            else: load_type(path))
        add_child(transfer)
    transfer.file_mode=FileDialog.FILE_MODE_SAVE_FILE if writing else FileDialog.FILE_MODE_OPEN_FILE
    transfer.title="Export object" if writing else "Import object"
    transfer.current_file=types[selected].name.validate_filename()+".bwobject" if writing else ""
    transfer.popup_centered_ratio(.75)

func save_type(path):
    var err=Obj.problem(types,book)
    if err:
        report(err,Red)
        return
    if path.get_extension().to_lower()!="bwobject": path+=".bwobject"
    var data=Obj.encode_type(Obj.collect(types,selected,book))
    err=ed.Map.save_document(path,data)
    if err: report(err,Red)
    else: report("Exported "+path.get_file(),Mint)

func load_type(path):
    var result=Obj.load_type(path)
    if result.has("error"): report(result.error,Red)
    else: paste_type(result)
