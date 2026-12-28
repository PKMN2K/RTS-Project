extends "res://inspector_ui.gd"
## One draft for the entire mission. Apply commits one World Editor undo step.
const Rules=preload("res://triggers.gd")
const Picker=preload("res://trigger_map.gd")
const VIOLET=Color("c6afff")
const HUES=[Gold,Mint,VIOLET]
const HELP="Select a block to edit it. Triggers run from top to bottom on the simulation clock."
var ed
var rules=[]
var waves=true
var active=-1
var section=0
var row=0
var search
var library=Control.new()
var list=ScrollContainer.new()
var flow=Control.new()
var scroll=ScrollContainer.new()
var form=Control.new()
var heading=Control.new()
var ask=ConfirmationDialog.new()
var subtitle
var counter
var results
var stats={}
var tested=false
var dirty=false

func link(world):
    ed=world
    theme_setup()
    hide()
    caption(self,"VISUAL TRIGGER EDITOR",Rect2(81,21,324,30),22,Text,true)
    subtitle=caption(self,"",Rect2(82,48,396,22),15,Dim)
    button(self,"cancel","Cancel",Rect2(811,29,126,40),cancel,"Discard this draft    Esc")
    button(self,"apply","Apply to map    F8",Rect2(949,29,186,40),apply_changes,"Apply all changes together")
    button(self,"test","Playtest    F5",Rect2(1147,27,181,44),play,"Apply and start from the beginning",false,true)
    caption(self,"TRIGGERS",Rect2(35,106,152,27),17,Text,true)
    counter=caption(self,"",Rect2(187,106,99,27),15,Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)
    search=entry(self,"search","",Rect2(34,143,253,36))
    search.placeholder_text="Find a trigger"
    search.clear_button_enabled=true
    search.text_changed.connect(func(_s): show_list())
    scroller(list,library,Rect2(34,193,256,292))
    button(self,"new","+ New trigger",Rect2(34,496,252,37),add_rule.bind(false),"Add a mission start rule",true)
    button(self,"duplicate","Duplicate",Rect2(34,541,128,36),add_rule.bind(true))
    button(self,"delete","Delete",Rect2(170,541,116,36),delete_rule)
    button(self,"up","Move up",Rect2(34,585,128,36),shift.bind(-1))
    button(self,"down","Move down",Rect2(170,585,116,36),shift.bind(1))
    button(self,"waves","",Rect2(34,643,252,35),toggle_waves,"Toggle default enemy waves. Scripted orders still run.")
    node(self,heading,Rect2(334,107,573,51))
    scroller(scroll,flow,Rect2(334,164,578,509))
    node(self,form,Rect2(951,110,376,562))
    notice=caption(self,"",Rect2(37,704,879,34),16,Dim)
    results=caption(self,"",Rect2(920,703,409,36),16,Mint,true,HORIZONTAL_ALIGNMENT_RIGHT)
    ask.title="Discard changes?"
    ask.dialog_text="Leave the trigger editor without applying this draft?"
    ask.ok_button_text="Discard"
    ask.confirmed.connect(finish)
    add_child(ask)

func _draw():
    draw_rect(Rect2(0,0,1366,768),Color("061521"))
    for r in [Rect2(17,15,1332,68),Rect2(17,94,288,598),Rect2(318,94,608,598),Rect2(939,94,410,598),Rect2(17,701,1332,47)]:
        draw_style_box(style(Card,Line,12),r)
    draw_circle(Vector2(50,49),20,Pick)
    draw_polyline(PackedVector2Array([Vector2(43,41),Vector2(43,56),Vector2(57,56),Vector2(57,41)]),Mint,2,true)
    for p in [Vector2(43,41),Vector2(43,56),Vector2(57,41)]: draw_circle(p,3.8,Mint)
    draw_line(Vector2(35,632),Vector2(285,632),Line)
    draw_line(Vector2(334,160),Vector2(909,160),Line)

func scroller(view,canvas,area):
    view.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
    node(self,view,area)
    view.add_child(canvas)
    canvas.custom_minimum_size=Vector2(area.size.x-14,0)

func begin():
    rules=ed.doc.triggers.duplicate(true)
    waves=ed.doc.waves
    dirty=false
    search.clear()
    stats.clear()
    tested=ed.game.active_map==ed.doc
    if tested:
        for values in ed.game.m.fires: stats[int(values[0])]=values
    show()
    report(HELP)
    var demo=ed.title=="First Light" and rules.size()>1 and rules[1].actions.size()>1
    select_rule(1 if demo else 0,2 if demo else 0,1 if demo else 0)

func finish():
    get_viewport().gui_release_focus()
    hide()
    ed.cursor=Vector2i(-1,-1)
    ed.mouse=Vector2(-1,-1)
    ed.game.hud.queue_redraw()

func cancel():
    get_viewport().gui_release_focus()
    if dirty: ask.popup_centered()
    else: finish()

func apply_changes():
    if ask.visible: return false
    get_viewport().gui_release_focus()
    var error=Rules.problem(ed.doc.types,rules,waves)
    if error:
        report(error,Red)
        return false
    if dirty:
        ed.prior=ed.doc.duplicate(true)
        ed.doc.triggers=rules.duplicate(true)
        ed.doc.waves=waves
        ed.finish_stroke()
    finish()
    return true

func play():
    if apply_changes(): ed.play()

func _input(e):
    if not visible or ask.visible: return
    if e is InputEventMouseButton and e.pressed and e.button_index==MOUSE_BUTTON_LEFT:
        var focus=get_viewport().gui_get_focus_owner()
        if focus is LineEdit and not focus.get_global_rect().has_point(e.position): focus.release_focus()
    if not e is InputEventKey or not e.pressed or e.echo: return
    match e.keycode:
        KEY_F8: apply_changes()
        KEY_F5: play()
        KEY_ESCAPE: cancel()
        KEY_F:
            if not (e.ctrl_pressed or e.meta_pressed): return
            search.grab_focus()
            search.select_all()
        KEY_S:
            if not (e.ctrl_pressed or e.meta_pressed): return
            if apply_changes(): ed.act("save_as" if e.shift_pressed else "save")
        _: return
    get_viewport().set_input_as_handled()

func stats_visible(): return tested and not dirty

func status():
    subtitle.text=ed.title.left(32)+"     /     "+("Unapplied changes" if dirty else "Mission logic")
    results.text="F5   Test from the start     •     Ctrl + S   Save map"
    if stats_visible():
        var v=stats.get(active,[0,0,0,0])
        results.text="Last test     /     "+("Fired %d×   ·   Last at %.1f s"%[v[1],v[2]*.1] if v[1] else "Did not fire")
        if v[3]: results.text+="   ·   %d blocked"%v[3]
        results.add_theme_color_override("font_color",Red if v[3] else Mint)
    else: results.add_theme_color_override("font_color",Mint)
    controls.waves.text="Automatic red waves     "+("On" if waves else "Off")
    skin_item(controls.waves,waves)

func changed():
    var was=stats_visible()
    dirty=waves!=ed.doc.waves or rules!=ed.doc.triggers
    if was!=stats_visible(): show_list()
    status()
    if resting!=HELP: report(HELP)

func toggle_waves():
    waves=not waves
    changed()

func show_list():
    empty(library)
    counter.text="%d / %d"%[rules.size(),Rules.LIMIT]
    controls.new.disabled=rules.size()>=Rules.LIMIT
    controls.duplicate.disabled=active<0 or controls.new.disabled
    controls.delete.disabled=active<0
    controls.up.disabled=active<=0
    controls.down.disabled=active<0 or active>=rules.size()-1
    var y=0
    for i in rules.size():
        var r=rules[i]
        if search.text and r.name.findn(search.text)<0: continue
        var b=button(library,"rule"+str(i),"",Rect2(0,y,239,60),select_rule.bind(i),"",i==active)
        var tone=Mint if r.enabled else Dim
        caption(b,"%02d"%(i+1),Rect2(8,9,31,41),16,tone,true,HORIZONTAL_ALIGNMENT_CENTER)
        caption(b,r.name,Rect2(46,4,182,29),17,Text if r.enabled else Dim,true)
        var detail=Rules.title(0,r.event) if r.enabled else "Disabled"
        if stats_visible() and r.enabled: detail+="   ·   %d×"%stats.get(i,[0,0])[1]
        caption(b,detail,Rect2(46,29,182,24),14,Dim)
        y+=67
    if not y: caption(library,"No matches" if rules else "No triggers yet",Rect2(0,12,236,41),17,Dim)
    library.custom_minimum_size.y=maxi(55,y-7)

func select_rule(index,kind=0,slot=0):
    active=clampi(index,0,rules.size()-1) if rules else -1
    section=kind
    row=slot
    status()
    show_list()
    show_heading()
    show_flow()
    inspect()
    scroll.scroll_vertical=0
    if controls.has("rule"+str(active)): reveal(list,controls["rule"+str(active)])

func reveal(view,item):
    await get_tree().process_frame
    if is_instance_valid(item) and view.is_ancestor_of(item): view.ensure_control_visible(item)

func add_rule(copy):
    var r=rules[active].duplicate(true) if copy else Rules.new_rule()
    var base=r.name
    var i=2
    while rules.any(func(other): return other.name.nocasecmp_to(r.name)==0):
        r.name=base.left(28)+" "+str(i)
        i+=1
    var idx=active+1 if copy else rules.size()
    rules.insert(idx,r)
    search.clear()
    changed()
    select_rule(idx)

func delete_rule():
    rules.remove_at(active)
    changed()
    select_rule(active)

func shift(delta):
    var r=rules.pop_at(active)
    rules.insert(active+delta,r)
    changed()
    select_rule(active+delta,section,row)

func toggle(key):
    var r=rules[active]
    r[key]=not r[key]
    changed()
    show_list()
    show_heading()
    show_flow()

func show_heading():
    empty(heading)
    if active<0:
        caption(heading,"Build a mission",Rect2(2,0,500,42),22,Text,true)
        return
    var r=rules[active]
    var name_box=entry(heading,"name",r.name,Rect2(0,3,310,39))
    name_box.max_length=32
    var rename=func(s):
        if controls.get("name")!=name_box or r.name==s: return
        r.name=s
        changed()
        show_list()
    name_box.text_changed.connect(rename)
    name_box.focus_exited.connect(func(): rename.call(name_box.text))
    button(heading,"enabled","Enabled" if r.enabled else "Disabled",Rect2(320,3,112,39),toggle.bind("enabled"),"Disabled triggers stay on the map but never run.",r.enabled)
    button(heading,"once","Run once" if r.once else "Repeat",Rect2(442,3,130,39),toggle.bind("once"),"Repeat allows a trigger to fire again on a new event.",r.once)

func blocks(kind):
    var r=rules[active]
    return [r.event] if kind==0 else r.conditions if kind==1 else r.actions

func select_block(kind,slot):
    section=kind
    row=slot
    show_flow()
    inspect()
    reveal(scroll,controls[block_id(section,row)])

func block_id(kind,slot): return Rules.TITLES[kind].to_lower()+str(slot)

func add_block(kind):
    var group=blocks(kind)
    group.append(Rules.fresh(kind,1 if kind==1 else 3))
    changed()
    select_block(kind,group.size()-1)

func move_block(kind,slot,delta):
    var group=blocks(kind)
    var t=group.pop_at(slot)
    if delta:
        group.insert(slot+delta,t)
        slot+=delta
    changed()
    if group: select_block(kind,mini(slot,group.size()-1))
    else: select_block(0,0)

func show_flow():
    empty(flow)
    if active<0:
        caption(flow,"Add your first trigger to this map",Rect2(4,18,523,36),21,Text,true)
        button(flow,"first","+ New trigger",Rect2(4,74,206,42),add_rule.bind(false),"",false,true)
        flow.custom_minimum_size.y=136
        return
    var y=0
    for kind in 3:
        var group=blocks(kind)
        var color=HUES[kind]
        caption(flow,["WHEN    /    Event","IF    /    Conditions","THEN    /    Actions"][kind],Rect2(1,y,225,39),17,color,true)
        if kind==1:
            var any=rules[active].any
            button(flow,"any","Match any" if any else "Match all",Rect2(280,y+4,121,31),toggle.bind("any"),"Toggle between testing all conditions and testing any one.",any)
        if kind:
            var limit=Rules.CHECKS if kind==1 else Rules.ACTIONS
            var add=button(flow,"add_"+Rules.TITLES[kind].to_lower(),"+ "+Rules.TITLES[kind]+"   %d/%d"%[group.size(),limit],Rect2(410,y+4,151,31),add_block.bind(kind))
            add.disabled=group.size()>=limit
        y+=42
        if not group:
            caption(flow,"No conditions. The event alone starts the actions.",Rect2(7,y,539,36),16,Dim)
            y+=41
        for j in group.size():
            var t=group[j]
            var selected=kind==section and j==row
            var id=block_id(kind,j)
            var b=button(flow,id,"",Rect2(0,y,561 if not kind else 443,41),select_block.bind(kind,j),"",selected)
            var stripe=ColorRect.new()
            stripe.color=color
            stripe.mouse_filter=MOUSE_FILTER_IGNORE
            node(b,stripe,Rect2(7,9,3,23))
            caption(b,"%02d"%(j+1),Rect2(18,0,29,41),14,color,true)
            caption(b,Rules.title(kind,t),Rect2(47,0,176,41),16,Text,true)
            var summary=Rules.describe(ed.doc.types,kind,t)
            var c=caption(b,summary,Rect2(225,0,322 if not kind else 206,41),15,Mint if selected else Dim,false,HORIZONTAL_ALIGNMENT_RIGHT)
            controls[id+"_desc"]=c
            if kind:
                for k in 3:
                    var delta=[-1,1,0][k]
                    var move=button(flow,id+["Up","Down","Remove"][k],["↑","↓","×"][k],Rect2(449+k*38,y,35,41),move_block.bind(kind,j,delta),["Move earlier","Move later","Remove this block"][k])
                    move.disabled=(j+delta<0 or j+delta>=group.size()) if delta else kind==2 and group.size()==1
            y+=47
        y+=3
    flow.custom_minimum_size.y=y

func replace_op(index):
    var t=Rules.fresh(section,index+1)
    if section==0:
        rules[active].event=t
        if t.op==9 and not blocks(1): blocks(1).append(Rules.fresh(1,1))
        show_list()
    else: blocks(section)[row]=t
    changed()
    select_block(section,row)

func update_field(value,key):
    var t=blocks(section)[row]
    t[key]=value
    changed()
    controls[block_id(section,row)+"_desc"].text=Rules.describe(ed.doc.types,section,t)
    if t.has("cell"):
        controls.location.text="(%02d, %02d)"%[t.cell%44,t.cell/44]
        controls.cell.queue_redraw()

func field(t,key,x,y,w):
    var f=Rules.FIELDS[key]
    caption(form,f[0],Rect2(x,y,w,22),15,Dim,true)
    var area=Rect2(x,y+26,w,38)
    if key=="text":
        var edit=entry(form,key,t[key],area)
        edit.max_length=f[2]
        # Godot defers text_changed. Flush on blur and ignore callbacks from a replaced block.
        var change=func(s):
            if controls.get(key)==edit and t[key]!=s: update_field(s,key)
        edit.text_changed.connect(change)
        edit.focus_exited.connect(func(): change.call(edit.text))
    elif key in Rules.KINDS:
        var ids=Rules.kinds(ed.doc.types,key)
        var labels=ids.map(func(k): return ed.doc.types[k].name)
        choice(form,key,labels,ids.find(t[key]),area,func(i): update_field(ids[i],key))
    elif key in Rules.OPTIONS:
        choice(form,key,Rules.OPTIONS[key],t[key]-f[1],area,func(i): update_field(i+f[1],key))
    else:
        var spin=SpinBox.new()
        spin.min_value=f[1]
        spin.max_value=f[2]
        spin.value=t[key]
        spin.rounded=true
        var edit=spin.get_line_edit()
        edit.add_theme_stylebox_override("normal",style(Ink,Line))
        edit.add_theme_stylebox_override("focus",style(Color.TRANSPARENT,Mint))
        edit.add_theme_color_override("font_color",Text)
        spin.value_changed.connect(func(v): update_field(int(v),key))
        node(form,spin,area,key)

func inspect():
    empty(form)
    if active<0:
        caption(form,"MISSION BASICS",Rect2(7,4,362,36),18,Mint,true)
        for i in 3:
            caption(form,["01     Pick an event","02     Add conditions","03     Choose actions"][i],Rect2(7,71+i*110,360,32),19,HUES[i],true)
            caption(form,["Start on a timer, capture or unit event.","Check the relay, an army or a switch.","Set an objective or send reinforcements."][i],Rect2(7,104+i*110,362,31),16,Dim)
        return
    var t=blocks(section)[row]
    var schema=Rules.BLOCKS[section]
    var color=HUES[section]
    caption(form,Rules.TITLES[section].to_upper()+"    /    %02d"%(row+1),Rect2(8,0,360,30),17,color,true)
    choice(form,"op",schema.map(func(s): return s[0]),t.op-1,Rect2(8,41,360,41),replace_op)
    var fields=schema[t.op-1].slice(1)
    fields.erase("cell")
    var y=99
    for i in fields.size():
        var key=fields[i]
        var wide=key=="text" or fields.size()==1 or i==2 or "text" in fields
        field(t,key,8 if wide or not i else 193,y,360 if wide else 175)
        if wide or i==1: y+=78
    if t.has("cell"):
        caption(form,"TARGET CELL",Rect2(8,260,226,28),15,Mint,true)
        controls.location=caption(form,"(%02d, %02d)"%[t.cell%44,t.cell/44],Rect2(250,260,118,28),17,Text,true,HORIZONTAL_ALIGNMENT_RIGHT)
        var picker=node(form,Picker.new(),Rect2(12,299,352,176),"cell")
        picker.setup(ed.doc,t)
        picker.picked.connect(update_field.bind("cell"))
        caption(form,"Click or drag to choose a tile.",Rect2(8,483,360,27),16,Text,true)
        caption(form,"Uses nearby free tiles within 8 cells." if section==2 and t.op==5 else "Coordinates start at the upper left.",Rect2(8,511,360,26),15,Dim)
    else:
        var help=Label.new()
        help.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
        help.add_theme_color_override("font_color",Dim)
        help.add_theme_font_size_override("font_size",17)
        help.add_theme_constant_override("line_spacing",5)
        help.text=explain(t)
        caption(form,"HOW IT WORKS",Rect2(8,310,360,25),15,color,true)
        node(form,help,Rect2(8,348,355,190))

func explain(t):
    if section==0:
        return ["Runs on the opening frame before any orders. A restart also resets every switch and trigger.",
            "Runs at this exact time. If the conditions fail, the event passes. Use Conditions become true to wait for all requirements.",
            "First runs after one interval. Set the trigger to Repeat for successive checks. Pausing stops the clock.",
            "Fires when the chosen side takes control. Only ground units can capture the relay.",
            "A unit already in the area counts at mission start. A unit staying inside does not trigger another entry.",
            "Counts red units and outposts destroyed. Fires when the threshold is crossed.",
            "Runs once per simulation step if one or more of these objects were destroyed.",
            "Only units completed by the blue production queue count. Scripted arrivals do not count.",
            "Runs when the conditions first pass. To fire again, use Repeat and let the conditions become false before they pass again."][t.op-1]
    if section==1:
        return "Match all requires every condition. Match any needs just one. Conditions read the current battle state, including actions from earlier triggers." + (" All eight switches start off." if t.op==7 else "")
    return ["Replaces the current objective in the battle display. You can mark it complete in a later trigger.",
        "Marks the current objective as complete. End mission determines victory or defeat separately.",
        "Queues a briefing for three seconds of play. Keep the text short so players can read it during combat.",
        "Adds to the blue production budget immediately. Later triggers see the new balance.",
        "New units defend their arrival point.","Orders every mobile unit on the chosen side.",
        "Switches remember events between triggers. All eight start off and reset when the mission restarts.",
        "Ends the battle immediately. Place this at the end of the action list. Destroying a core can still decide the battle."][t.op-1]
