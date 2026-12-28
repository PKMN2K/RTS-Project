extends "res://inspector_ui.gd"
## A second view of the Object Editor transaction. Switching views does not commit or discard changes.
const Obj=preload("res://objects.gd")
const G=Obj.Gear
const Fx=preload("res://combat_fx.gd")
const HELP="Choose a weapon or ability. Assign it to a slot on the right, then press F5 to test."
const VIEW=Rect2(356,510,528,151)
var host
var selected=0
var skills=false
var search
var list=VBoxContainer.new()
var scroll=ScrollContainer.new()
var form=Control.new()
var loadout=Control.new()
var counter
var title
var readout
var detail
var clip={}
var clock=0.
var running=true
var tuning=false
var labels={}

class Icon extends Control:
    var item
    func _draw(): Fx.glyph(self,size*.5,item,G.hue(item))

func setup(parent):
    host=parent
    theme_setup()
    hide()
    set_process(false)
    set_process_input(false)
    notice=caption(self,"",Rect2(39,699,954,40),16,Dim)
    button(self,"manager","Models    F7",Rect2(1025,701,134,36),models)
    caption(self,"WEAPONS & ABILITIES",Rect2(81,21,415,31),22,Text,true)
    title=caption(self,"",Rect2(82,47,456,24),15,Dim)
    button(self,"copy","Copy",Rect2(543,29,68,41),copy_item,"Copy this definition between maps    Ctrl + C")
    button(self,"paste","Paste",Rect2(618,29,74,41),paste_item,"Paste an independent definition    Ctrl + V").disabled=true
    button(self,"back","Objects    F4",Rect2(709,29,137,41),back,"Edit units, buildings and models without losing these edits")
    button(self,"cancel","Cancel",Rect2(872,29,97,41),host.cancel,"Discard all unapplied object and combat edits    Esc")
    button(self,"apply","Apply to map",Rect2(978,29,159,41),commit.bind(false),"Apply the whole transaction to this map    F6")
    button(self,"test","Playtest     F5",Rect2(1152,27,173,45),commit.bind(true),"Apply this edit and test the map",false,true)
    caption(self,"Library",Rect2(37,105,171,35),22,Text,true)
    counter=caption(self,"",Rect2(197,108,106,30),15,Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)
    for i in 2:
        button(self,["weapons","abilities"][i],["Weapons","Abilities"][i],Rect2(37+137*i,151,130,36),category.bind(i==1))
    search=entry(self,"search","",Rect2(37,198,267,37))
    search.placeholder_text="Search by name or effect…"
    search.clear_button_enabled=true
    search.text_changed.connect(func(_s): refresh(false))
    node(self,scroll,Rect2(37,247,274,358))
    scroll.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
    list.size_flags_horizontal=SIZE_EXPAND_FILL
    scroll.add_child(list)
    button(self,"new","+  New weapon",Rect2(37,620,267,41),create_item,"Start with an independent definition")
    node(self,form,Rect2(336,94,567,588))
    node(self,loadout,Rect2(916,94,432,588))
    form.mouse_filter=MOUSE_FILTER_IGNORE
    loadout.mouse_filter=MOUSE_FILTER_IGNORE
    button(self,"animate","Pause preview",Rect2(1168,701,157,36),toggle_preview,"Pause or resume the firing preview")

func begin():
    get_viewport().gui_release_focus()
    host.preview.view.render_target_update_mode=SubViewport.UPDATE_DISABLED
    host.preview.opened=false
    host.preview.rotating=false
    search.clear()
    show()
    move_to_front()
    set_process_input(true)
    set_process(running)
    var id=host.types[host.selected].weapon
    if not id and not host.book.has(selected): id=Obj.keys(host.book).front() if host.book else 0
    display(id if id else selected)

func dismiss():
    get_viewport().gui_release_focus()
    hide()
    set_process_input(false)
    set_process(false)
    empty(form)
    empty(loadout)
    empty(list)
    labels.clear()

func models():
    dismiss()
    host.manager.begin()

func back():
    dismiss()
    host.preview.opened=true
    host.preview.view.render_target_update_mode=SubViewport.UPDATE_ALWAYS
    host.display(host.selected)

func commit(testing):
    get_viewport().gui_release_focus()
    var err=Obj.problem(host.types,host.book)
    if err:
        report(err,Red)
        return false
    if testing: host.play()
    else: host.apply_changes(false)
    return true

func _input(e):
    if not visible or host.dialog_open(): return
    if e is InputEventMouseButton and e.button_index==MOUSE_BUTTON_LEFT and e.pressed:
        var focus=get_viewport().gui_get_focus_owner()
        if focus is LineEdit and not focus.get_global_rect().has_point(e.position): focus.release_focus()
    if not e is InputEventKey or not e.pressed or e.echo: return
    if e.ctrl_pressed or e.meta_pressed:
        match e.keycode:
            KEY_F:
                search.grab_focus()
                search.select_all()
            KEY_S:
                if commit(false): host.ed.act("save_as" if e.shift_pressed else "save")
            KEY_D: duplicate_item()
            KEY_C,KEY_V:
                if get_viewport().gui_get_focus_owner() is LineEdit: return
                if e.keycode==KEY_C: copy_item()
                else: paste_item()
            _: return
    else:
        match e.keycode:
            KEY_F4: back()
            KEY_F5: commit(true)
            KEY_F8:
                if commit(false): host.ed.act("triggers")
            KEY_F6: commit(false)
            KEY_F7: models()
            KEY_ESCAPE: host.cancel()
            _: return
    get_viewport().set_input_as_handled()

func current(): return host.book.get(selected,{})
func owner_spec(): return host.types[host.selected]
func used_by(id):
    var result=[]
    for p in host.types.values():
        if id in G.slots(p): result.append(p.name)
    return result

func headline():
    var changed=host.types!=host.ed.doc.types or host.book!=host.ed.doc.book
    title.text=host.ed.title.left(34)+("     •     Unapplied edits" if changed else "     /     Map library")
    if current():
        var a=current()
        readout.text=G.summary(a)
        if tuning and not skills and a.shot:
            var seconds=ceilf(10.*a.reach/a.velocity)*.1
            readout.text="At max range    •    %.1f s to impact"%seconds
        var names=used_by(selected)
        detail.text="Used by  "+", ".join(names) if names else "Unassigned"
        detail.tooltip_text=", ".join(names)
        if labels.has(selected): labels[selected].text=a.name
        controls.delete.disabled=not names.is_empty()
        controls.delete.tooltip_text="Unassign from "+", ".join(names)+" first" if names else "Delete this definition"

func category(abilities):
    skills=abilities
    search.clear()
    for id in Obj.keys(host.book):
        if bool(host.book[id].effect)==skills:
            display(id)
            return
    display(0)

func display(id):
    if selected!=id: tuning=false
    selected=id if host.book.has(id) else 0
    if selected: skills=bool(current().effect)
    clock=0.
    refresh(true)
    build_form()
    build_loadout()
    headline()
    report(HELP)
    queue_redraw()

func refresh(follow):
    empty(list)
    labels.clear()
    skin_item(controls.weapons,not skills)
    skin_item(controls.abilities,skills)
    controls.new.text="+  New ability" if skills else "+  New weapon"
    counter.text="%d / %d"%[host.book.size(),G.MAX_ITEMS]
    for id in Obj.keys(host.book):
        var a=host.book[id]
        if bool(a.effect)!=skills: continue
        var family=G.EFFECTS[a.effect] if skills else G.SHOTS[a.shot]
        var needle=search.text.strip_edges()
        if needle and (a.name+" "+family).findn(needle)<0: continue
        var row=button(list,"item"+str(id),"",Rect2(0,0,245,46),display.bind(id),a.name+"    •    "+G.summary(a),id==selected)
        row.custom_minimum_size.y=46
        icon(row,a,Rect2(3,4,39,38))
        labels[id]=caption(row,a.name,Rect2(44,2,174,23),17,Mint if id==selected else Text,true)
        caption(row,family,Rect2(44,23,186,19),14,Dim)
        var n=used_by(id).size()
        if n: caption(row,str(n),Rect2(223,5,22,35),15,Mint,true,HORIZONTAL_ALIGNMENT_CENTER)
        if follow and id==selected: reveal.call_deferred(row)
    if not labels: caption(list,"No matches",Rect2(0,0,240,30),16,Dim).custom_minimum_size.y=30

func icon(parent,a,r):
    var image=Icon.new()
    image.item=a
    image.mouse_filter=MOUSE_FILTER_IGNORE
    node(parent,image,r)

func reveal(row):
    for i in 2: await get_tree().process_frame
    if is_instance_valid(row) and row.is_inside_tree(): scroll.ensure_control_visible(row)

func insert(item):
    var k=Obj.gear_id(host.book)
    if k<0:
        report("This map has 64 definitions. Delete an unused item first.",Red)
        return
    item.name=Obj.unique_name(host.book,item.name)
    host.book[k]=item
    search.clear()
    display(k)
    controls.name.grab_focus()
    controls.name.select_all()
    report("Name your new definition, then assign it on the right.",Mint)

func create_item():
    var a=G.presets()[5 if skills else 2]
    a.name="New ability" if skills else "New weapon"
    insert(a)

func duplicate_item():
    get_viewport().gui_release_focus()
    if selected: insert(current().duplicate())

func copy_item():
    if not selected: return
    clip=current().duplicate()
    controls.paste.disabled=false
    report("Copied "+clip.name+". Paste here or on another map.",Mint)

func paste_item():
    if clip: insert(clip.duplicate())

func remove_item():
    if not selected or used_by(selected): return
    host.book.erase(selected)
    category(skills)

func dropdown(key,name_text,items,idx,x,y,width,handler,hint):
    caption(form,name_text,Rect2(x,y,width,20),15,Dim,true)
    choice(form,key,items,idx,Rect2(x,y+23,width,36),handler,hint)

func numeric(key,name_text,x,y,step,owner=false):
    var parent=loadout if owner else form
    var a=owner_spec() if owner else current()
    var width=185 if owner else 166
    var fields=Obj.fields if owner else Obj.powers if skills else Obj.guns
    var f=fields[fields.find_custom(func(v): return v[0]==key)]
    var effect=a.get("effect",0)
    var div=G.factor(key,effect)
    var lo=int(f[1])
    var hi=int(f[2])
    if key=="power":
        if effect in G.FORCE: hi=1200
        if effect==7: hi=300
    if key=="blast" and skills and (a.aim==G.AREA or (a.aim==G.SELF and effect not in G.ALLIES)): lo=25
    var hint="%s    •    %s to %s"%[name_text,lo/div,hi/div]
    caption(parent,name_text,Rect2(x,y,width,20),15,Dim,true)
    var e=entry(parent,key,G.value(a,key),Rect2(x+35,y+23,width-70,36),hint)
    e.alignment=HORIZONTAL_ALIGNMENT_CENTER
    e.max_length=9
    var edit=func(delta):
        if controls.get(key)!=e: return
        var raw=e.text.strip_edges().replace(",",".")
        var value=raw.to_float()
        if raw.is_valid_float() and is_finite(value) and absf(value)<100000.:
            var raw_number=roundi(value*div)+delta
            a[key]=clampi(raw_number,lo,hi)
            if a[key]!=raw_number: report(hint,Gold)
        else: report("Enter a valid number. "+hint,Red)
        e.text=G.value(a,key)
        headline()
    e.focus_exited.connect(edit.bind(0))
    button(parent,key+"-","−",Rect2(x,y+23,32,36),edit.bind(-step),hint)
    button(parent,key+"+","+",Rect2(x+width-32,y+23,32,36),edit.bind(step),hint)

func change(idx,key):
    var a=current()
    a[key]=idx
    if key=="shot" and idx in [2,3] and not a.curve: a.curve=280
    if key=="effect":
        if idx==7: a.power=mini(a.power,300)
        if idx in G.FORCE: a.power=mini(a.power,1200)
    if a.effect and not a.blast and (a.aim==G.AREA or (a.aim==G.SELF and a.effect not in G.ALLIES)):
        a.blast=300
    display(selected)

func rename_item(e):
    if controls.get("name")!=e: return
    current().name=e.text.strip_edges()
    if selected in G.slots(owner_spec()): build_loadout()
    headline()

func switch_page():
    tuning=not tuning
    build_form()
    headline()

func projectile_form(a):
    dropdown("shot","Shape",G.SHOTS,a.shot,21,109,166,change.bind("shot"),"Choose an instant beam or a traveling projectile")
    dropdown("tint","Effect color",G.TINTS,a.tint,200,109,166,change.bind("tint"),"Color of the shot and hit")
    numeric("width","Width (%)",380,109,10)
    if a.shot:
        numeric("velocity","Speed (cells/s)",21,182,100)
        numeric("tail","Trail length (%)",200,182,10)
        numeric("curve","Arc height (cells)",380,182,25)
    caption(form,"FLIGHT",Rect2(21,260,250,24),14,Mint,true)
    var text="Travels with the target. A destroyed target cancels the hit." if a.shot else "A beam hits immediately and leaves a brief streak."
    caption(form,text,Rect2(21,286,525,30),16,Text)
    readout=caption(form,"",Rect2(21,332,525,26),17,G.hue(a),true)
    detail=caption(form,"",Rect2(21,359,525,26),15,Dim)
    caption(form,"PREVIEW",Rect2(35,423,99,24),13,Mint,true)
    caption(form,"Visual size and arc do not change collision or splash.",Rect2(35,532,498,28),15,Text,false,HORIZONTAL_ALIGNMENT_CENTER)

func build_form():
    empty(form)
    var a=current()
    if not a:
        caption(form,"Create a definition in the library to begin.",Rect2(25,25,510,48),19,Dim)
        return
    caption(form,"Ability" if skills else "Weapon",Rect2(21,12,198,36),22,Text,true)
    if not skills:
        button(form,"projectile","Impact" if tuning else "Projectile…",Rect2(202,13,138,35),switch_page,"Switch between impact and projectile settings",tuning)
    button(form,"duplicate","Duplicate",Rect2(349,13,111,35),duplicate_item,"Copy this item to make an independent variant    Ctrl + D")
    button(form,"delete","Delete",Rect2(469,13,77,35),remove_item)
    var e=entry(form,"name",a.name,Rect2(21,57,525,38),"Names are unique within this map. Renaming keeps existing links.")
    e.max_length=Obj.NAME_LIMIT
    e.text_changed.connect(func(_s): rename_item(e))
    e.focus_exited.connect(rename_item.bind(e))
    if tuning and not skills:
        projectile_form(a)
        return
    if skills:
        dropdown("effect","Effect",G.EFFECTS.slice(1),a.effect-1,21,109,166,func(i): change(i+1,"effect"),G.HELP[a.effect])
        dropdown("aim","Cast on",G.AIMS,a.aim,200,109,166,change.bind("aim"),"Caster fires immediately. Area and single target wait for a left click.")
    else:
        dropdown("shot","Projectile",G.SHOTS,a.shot,21,109,166,change.bind("shot"),"Beams hit instantly. Other shots track their target for a fixed travel time.")
        if a.shot: numeric("velocity","Speed (cells/s)",200,109,100)
        else:
            caption(form,"Travel",Rect2(200,109,166,20),15,Dim,true)
            caption(form,"Instant",Rect2(201,133,166,35),17,Mint,true)
    dropdown("targets","Affects" if skills else "Targets",Obj.TARGETS.slice(1),a.targets-1,380,109,166,
        func(i): change(i+1,"targets"),"Ground includes buildings. Range is measured between centers.")
    if not skills: numeric("damage","Damage",21,182,1)
    elif a.effect==4: numeric("duration","Stasis time (s)",21,182,1)
    else: numeric("power",["","Damage","Health restored","Shield HP","","Push (cells)","Pull (cells)","Extra speed (%)"][a.effect],21,182,25 if a.effect in G.FORCE else 5)
    if skills and a.aim==G.SELF:
        caption(form,"Origin",Rect2(200,182,166,20),15,Dim,true)
        caption(form,"Caster",Rect2(200,207,166,34),17,Mint,true)
    else: numeric("reach","Range (cells)",200,182,25)
    numeric("delay","Cooldown (s)",380,182,1)
    numeric("blast","Radius (cells)" if skills else "Splash (cells)",21,255,25)
    if skills: numeric("cost","Energy cost",200,255,5)
    else: numeric("falloff","Splash damage (%)",200,255,5)
    dropdown("tint","Effect color",G.TINTS,a.tint,380,255,166,change.bind("tint"),"Team color changes with the shooter’s side.")
    var duration=skills and a.effect in G.TIMED and a.effect!=4
    if duration: numeric("duration","Duration (s)",21,328,5)
    readout=caption(form,"",Rect2(200 if duration else 21,334,346 if duration else 522,26),17,G.hue(a),true)
    detail=caption(form,"",Rect2(200 if duration else 21,359,346 if duration else 522,26),15,Dim)
    caption(form,"PREVIEW",Rect2(35,423,99,24),13,Mint,true)
    caption(form,G.HELP[a.effect],Rect2(35,532,498,28),15,Text,false,HORIZONTAL_ALIGNMENT_CENTER)

func choose_owner(i,ids):
    host.selected=ids[i]
    build_loadout()
    headline()

func build_loadout():
    empty(loadout)
    var p=owner_spec()
    caption(loadout,"Loadout",Rect2(22,11,210,37),22,Text,true)
    caption(loadout,"BUILDING" if Obj.building(p) else "AIR" if p.height else "GROUND",Rect2(264,16,143,29),14,Mint,true,HORIZONTAL_ALIGNMENT_RIGHT)
    var ids=Obj.keys(host.types)
    var names=ids.map(func(k): return host.types[k].name)
    choice(loadout,"owner",names,ids.find(host.selected),Rect2(89,56,320,40),choose_owner.bind(ids),"Choose the type to equip. Applies to placed and trained copies.")
    var portrait=TextureRect.new()
    portrait.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
    portrait.texture=host.ed.game.hud.portraits.get(host.selected)
    node(loadout,portrait,Rect2(18,51,66,49))
    caption(loadout,"PRIMARY WEAPON",Rect2(22,117,315,23),14,Mint,true)
    caption(loadout,"ACTIVE ABILITIES",Rect2(22,218,315,23),14,Mint,true)
    for slot in 4:
        var id=G.slots(p)[slot]
        var y=149 if not slot else 249+(slot-1)*58
        var key=G.KEYS[slot-1] if slot else ""
        var text=host.book[id].name if id else "Empty" if slot else "Local weapon" if p.targets else "Unarmed"
        var row=button(loadout,"link"+str(slot),"",Rect2(22,y,241,46),go_to.bind(id,slot),"View this definition" if id else "Open the list to choose a definition",id and id==selected)
        if slot: caption(row,key,Rect2(4,3,32,40),16,Gold,true,HORIZONTAL_ALIGNMENT_CENTER)
        elif id: icon(row,host.book[id],Rect2(0,3,40,40))
        caption(row,text,Rect2(39 if slot or id else 14,3,194,40),16,Text if id else Dim,true)
        var ok=selected and bool(slot)==skills and id!=selected
        var title_text=("Swap" if id else "Move") if ok and selected in p.slots else "Assign"
        var help_text="Assign "+current().get("name","")+" here" if ok else "Choose an ability first" if slot else "Choose a weapon first"
        var equip=button(loadout,"equip"+str(slot),title_text,Rect2(271,y,93,46),assign.bind(slot,selected),help_text,false,bool(ok))
        equip.disabled=not ok
        var clear=button(loadout,"clear"+str(slot),"×",Rect2(372,y,37,46),assign.bind(slot,0),"Clear this ability" if slot else "Return to the local weapon in Objects")
        clear.disabled=not id
    caption(loadout,"ENERGY",Rect2(22,439,267,24),14,Mint,true)
    numeric("energy","Capacity",22,470,10,true)
    numeric("regen","Recovery per second",224,470,1,true)
    caption(loadout,"Select a linked name to edit its definition.",Rect2(22,542,388,28),15,Dim)

func go_to(id,slot):
    search.clear()
    if id: display(id)
    else: category(slot>0)

func assign(slot,id):
    var p=owner_spec()
    if not slot: p.weapon=id
    else:
        if id in p.slots and id: p.slots[p.slots.find(id)]=p.slots[slot-1]
        p.slots[slot-1]=id
    build_loadout()
    refresh(false)
    headline()
    var err=Obj.gear_problem(host.types,host.book)
    if err: report(err,Gold)
    else: report(("Assigned "+host.book[id].name+" to " if id else "Cleared slot on ")+p.name+".",Mint)

func toggle_preview():
    running=not running
    controls.animate.text="Pause preview" if running else "Run preview"
    set_process(running)

func _process(dt):
    if running:
        clock+=dt
        queue_redraw()

func _draw():
    draw_rect(Rect2(0,0,1366,768),Color("061521"))
    for r in [Rect2(17,15,1332,68),Rect2(17,94,306,588),Rect2(336,94,567,588),Rect2(916,94,433,588),Rect2(17,691,1332,57)]:
        draw_style_box(style(Card,Line,12),r)
    var center=Vector2(50,49)
    draw_circle(center,19,Pick)
    draw_arc(center,10,0,TAU,28,Mint,2,true)
    for i in 4:
        var dir=Vector2.from_angle(PI*.5*i)
        draw_line(center+dir*6,center+dir*15,Mint,2,true)
    var a=current()
    if not a: return
    draw_style_box(style(Color("071b29"),Line,9),VIEW)
    for x in 21:
        for y in 5: draw_circle(Vector2(369+25*x,529+24*y),1,Color("244255"))
    var left=Vector2(441,589)
    var right=Vector2(794,589)
    var c=G.hue(a)
    var p=owner_spec()
    var pos=left
    var dur=clampf(800./a.get("velocity",1000),.3,1.45) if a.get("shot",0) else .23
    var t=fmod(clock,dur+.9)
    var k=minf(1.,t/dur)
    var at=right
    var ally=a.effect in G.ALLIES
    if a.effect and a.aim==G.SELF:
        pos=Vector2(620,585)
        at=pos
        right=pos+Vector2(96,0)
    if a.effect in G.FORCE: right.x+=sin(minf(t,1.)*PI)*(-51 if a.effect==6 else 40)
    if a.effect==7: pos.x+=sin(minf(t,1.)*PI)*65
    draw_dashed_line(left,right,Line,1,6)
    for offset in [34,43]:
        draw_arc(pos,offset,0,TAU,44,Color(c,.28),1,true)
    var image=host.ed.game.hud.portraits.get(host.selected)
    if image: draw_texture_rect(image,Rect2(pos-Vector2(49,35),Vector2(98,70)),false)
    if at!=pos or not ally:
        var col=Mint if ally else Red
        for i in 3: draw_arc(right,9+8*i,0,TAU,32,Color(col,.85-.18*i),2,true)
        draw_circle(right,4,col)
    if not a.effect and k<1.: Fx.trace(self,left+Vector2(28,0),right,k,a,c,minf(55.,a.curve*.16))
    elif a.effect==1 and t<.35: Fx.lightning(self,pos,at,c,t)
    if t>dur:
        Fx.pulse(self,at,clampf(a.blast*.14,21.,48.),(t-dur)/.9,c,a.effect)
    if a.effect==3 or a.effect==4:
        draw_arc(at,39,0,TAU,38,c,2.2,true)
    if not a.effect:
        var speed="Instant" if not a.shot else G.value(a,"velocity")+" cells/s"
        draw_string(Bold,Vector2(745,537),speed,HORIZONTAL_ALIGNMENT_RIGHT,122,14,Dim)
