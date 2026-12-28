extends "res://inspector_ui.gd"
## Model editing shares F4's transaction. Only types referencing a bundle keep it in the map.
const Tools=preload("res://model_tools.gd")
const Obj=Tools.Obj
const Model=Tools.Model
const VIEW=Rect2(336,154,562,310)
const HELP="Drag to orbit, scroll to zoom. Drop a model or a DDS file to replace the selected layer."
const CHANNEL=preload("res://texture_inspector.gdshader")
const ACTIONS=["Idle","Move","Attack","Moving attack","Z","X","C"]
const SPEEDS=[.25,.5,1.,1.5,2.]
var host
var catalog
var preview=preload("res://model_bay.gd").new()
var list=VBoxContainer.new()
var scroll=ScrollContainer.new()
var inspector=Control.new()
var player=Control.new()
var scope=Control.new()
var headline
var search
var meter
var file_dialog
var operation=""
var all_users=false
var motion=false
var layer=""
var alpha=false
var clipboard
var original={}
var zoom=1.
var sheet=preload("res://texture_view.gd").new()

func setup(owner_ui):
    host=owner_ui
    catalog=host.catalog
    theme_setup()
    hide()
    set_process(false)
    set_process_input(false)
    preview.game=host.ed.game
    add_child(preview)
    notice=caption(self,"",Rect2(37,699,748,40),16,Dim)
    caption(self,"MODELS & TEXTURES",Rect2(81,21,420,31),22,Text,true)
    headline=caption(self,"",Rect2(82,47,410,24),15,Dim)
    button(self,"back","Objects   F4",Rect2(555,29,128,41),back,"Edit scale, orientation and type properties")
    button(self,"combat","Combat   F6",Rect2(691,29,130,41),combat,"Edit powers without losing this draft")
    button(self,"cancel","Cancel",Rect2(839,29,102,41),host.cancel,"Discard pending edits    Esc")
    button(self,"apply","Apply to map",Rect2(950,29,186,41),commit.bind(false),"Commit all pending edits as one undo step    F7")
    button(self,"test","Playtest     F5",Rect2(1151,27,174,45),commit.bind(true),"Apply changes and test in battle",false,true)

    caption(self,"Map roster",Rect2(36,104,157,36),22,Text,true)
    controls.count=caption(self,"",Rect2(193,106,92,34),15,Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)
    search=entry(self,"search","",Rect2(36,150,249,37))
    search.placeholder_text="Find a type or model…"
    search.clear_button_enabled=true
    search.text_changed.connect(func(_s): roster(false))
    node(self,scroll,Rect2(35,199,255,384))
    scroll.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
    list.size_flags_horizontal=SIZE_EXPAND_FILL
    scroll.add_child(list)
    caption(self,"EMBEDDED ART",Rect2(36,594,246,22),14,Mint,true)
    meter=caption(self,"",Rect2(36,618,250,28),16,Text)
    for area in [[player,Rect2(318,94,598,588)],[inspector,Rect2(929,155,420,380)],[scope,Rect2(929,541,420,141)]]:
        node(self,area[0],area[1])
        area[0].mouse_filter=MOUSE_FILTER_IGNORE
    var shade=node(self,ColorRect.new(),VIEW)
    shade.color=Ink
    shade.mouse_filter=MOUSE_FILTER_IGNORE
    sheet.visibility_changed.connect(func(): shade.visible=sheet.visible)
    node(self,sheet,Rect2(336,196,562,268))
    sheet.hide()
    button(self,"textures","Textures",Rect2(948,111,186,36),tab.bind(false))
    button(self,"motion","Animations",Rect2(1142,111,187,36),tab.bind(true))
    button(self,"copy","Copy",Rect2(797,701,75,36),copy_asset,"Copy the complete appearance between maps    Ctrl + C")
    button(self,"paste","Paste",Rect2(879,701,79,36),paste_asset,"Link the copied appearance    Ctrl + V").disabled=true
    button(self,"portable","Save model…",Rect2(971,701,161,36),choose.bind("bwmodel"),"Save a portable .bwmodel with textures, finish and clip choices")
    button(self,"zip","Source ZIP…",Rect2(1141,701,184,36),choose.bind("zip"),"Export raw M3 and current DDS files without rendering settings")

func asset(): return catalog.appearance(host.types[host.selected])
func links(): return Tools.owners(host.types,catalog,host.selected)
func busy(): return file_dialog and file_dialog.visible

func begin():
    get_viewport().gui_release_focus()
    host.preview.view.render_target_update_mode=SubViewport.UPDATE_DISABLED
    host.preview.opened=false
    host.preview.rotating=false
    if not preview.view:
        preview.create_view()
        preview.view.size=Vector2i(1012,558)
    preview.view.render_target_update_mode=SubViewport.UPDATE_ALWAYS
    preview.team=host.ed.team
    preview.opened=true
    preview.paused=false
    preview.rate=1.
    original=host.types.duplicate(true)
    search.clear()
    motion=false
    show()
    move_to_front()
    set_process_input(true)
    set_process(true)
    display(host.selected)

func dismiss():
    get_viewport().gui_release_focus()
    hide()
    set_process(false)
    set_process_input(false)
    preview.opened=false
    preview.rotating=false
    preview.view.render_target_update_mode=SubViewport.UPDATE_DISABLED
    if preview.actor:
        preview.actor.queue_free()
        preview.actor=null
    preview.model=null
    sheet.release()
    if controls.has("tools"): close_tools()
    original={}
    for panel in [player,scope,inspector,list]: empty(panel)

func back():
    dismiss()
    host.preview.opened=true
    host.preview.view.render_target_update_mode=SubViewport.UPDATE_ALWAYS
    host.display(host.selected)

func combat():
    dismiss()
    host.armory.begin()

func commit(testing):
    get_viewport().gui_release_focus()
    var error=Obj.problem(host.types,host.book)
    if error:
        report(error,Red)
        return false
    if testing: host.play()
    else: host.apply_changes(false)
    return true

func _input(e):
    if not visible or host.dialog_open(): return
    if e is InputEventKey and e.pressed and not e.echo:
        if e.ctrl_pressed or e.meta_pressed:
            match e.keycode:
                KEY_F:
                    search.grab_focus()
                    search.select_all()
                KEY_S:
                    if commit(false): host.ed.act("save_as" if e.shift_pressed else "save")
                KEY_C,KEY_V:
                    if get_viewport().gui_get_focus_owner() is LineEdit: return
                    if e.keycode==KEY_C: copy_asset()
                    else: paste_asset()
                _: return
        else:
            match e.keycode:
                KEY_F4: back()
                KEY_F5: commit(true)
                KEY_F8:
                    if commit(false): host.ed.act("triggers")
                KEY_F6: combat()
                KEY_F7: commit(false)
                KEY_ESCAPE:
                    if sheet.visible: inspect()
                    else: host.cancel()
                KEY_SPACE:
                    if get_viewport().gui_get_focus_owner() is LineEdit: return
                    pause_clip()
                _: return
        get_viewport().set_input_as_handled()
    if e is InputEventMouseButton:
        if e.button_index==MOUSE_BUTTON_LEFT:
            var drag=e.pressed and VIEW.has_point(e.position)
            sheet.drag=drag and sheet.visible
            preview.rotating=drag and not sheet.visible
            if drag: get_viewport().gui_release_focus()
        if VIEW.has_point(e.position) and e.pressed and e.button_index in [MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN]:
            var step=1.18 if e.button_index==MOUSE_BUTTON_WHEEL_UP else 1./1.18
            if sheet.visible: sheet.magnify(e.position-sheet.position,step)
            else: magnify(zoom*step)
            get_viewport().set_input_as_handled()
    elif e is InputEventMouseMotion and sheet.drag:
        sheet.origin+=e.relative
        sheet.update_pan()
    elif e is InputEventMouseMotion and preview.rotating:
        preview.heading+=e.relative.x*.012
        preview.pitch=clampf(preview.pitch+e.relative.y*.008,-1.5,1.5)
        preview.facing=true
        controls.spin.text="Spin"

func display(id):
    sheet.release()
    host.selected=id
    all_users=false
    layer=""
    alpha=false
    preview.paused=false
    magnify(1.)
    refresh(true)
    report(HELP)

func refresh(reset=false):
    var a=asset()
    var was=preview.actor.current if preview.actor else ""
    var angle=[preview.heading,preview.pitch,preview.facing]
    var adj=catalog.adjustment(host.types[host.selected])
    preview.show_asset(a,adj[0],adj[1])
    if not reset:
        preview.heading=angle[0]
        preview.pitch=angle[1]
        preview.facing=angle[2]
        if was in preview.labels:
            preview.clip_index=preview.labels.find(was)
            preview.play_clip()
    var changed=host.types!=host.ed.doc.types or host.book!=host.ed.doc.book
    headline.text=host.ed.title.left(30)+("     •     Unapplied edits" if changed else "     /     Map library")
    roster(true)
    playback()
    tab(motion)
    scope_panel()
    queue_redraw()

func reveal(row):
    await get_tree().process_frame
    await get_tree().process_frame
    if is_instance_valid(row) and row.is_inside_tree(): scroll.ensure_control_visible(row)

func roster(follow):
    empty(list)
    var hud=host.ed.game.hud
    if follow: hud.portraits_update(host.types)
    var count=0
    var term=search.text.strip_edges()
    for id in Obj.keys(host.types):
        var p=host.types[id]
        var file=catalog.appearance(p).path.get_file()
        if term and (p.name+" "+file).findn(term)<0: continue
        var selected=id==host.selected
        var row=button(list,"item"+str(id),"",Rect2(0,0,234,56),display.bind(id),p.name+"    /    "+file,selected)
        row.custom_minimum_size.y=56
        if hud.portraits.has(id): picture(row,hud.portraits[id],Rect2(4,4,63,46))
        caption(row,p.name,Rect2(72,3,153,27),18,Mint if selected else Text,true)
        caption(row,file,Rect2(72,28,153,23),14,Gold if typeof(p.model)==TYPE_OBJECT else Dim)
        if selected and follow: reveal.call_deferred(row)
        count+=1
    if not count: caption(list,"No matching types",Rect2(0,0,241,35),16,Dim).custom_minimum_size.y=35
    controls.count.text="%d types"%count
    meter.text="%.2f MiB  /  32 MiB"%(Tools.usage(host.types)/1048576.)

func picture(parent,texture,area):
    var pic=TextureRect.new()
    pic.texture=texture
    pic.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
    pic.mouse_filter=MOUSE_FILTER_IGNORE
    return node(parent,pic,area)

func playback():
    empty(player)
    var a=asset()
    var p=host.types[host.selected]
    var name_label=caption(player,a.path.get_file(),Rect2(19,10,305,40),22,Text,true)
    name_label.tooltip_text=a.path.get_file()
    for i in 3:
        button(player,["white","blue","red"][i],["Neutral","Blue","Red"][i],Rect2(328+87*i,14,80,34),team.bind(i),"Check the team mask",preview.team==i)
    picture(player,preview.view.get_texture(),Rect2(VIEW.position-player.position,VIEW.size))
    caption(player,"DRAG TO ORBIT",Rect2(31,67,160,25),13,Dim,true)
    button(player,"zoom","%d%%"%roundi(100*zoom),Rect2(499,71,70,29),home,"Wheel to zoom. Click to reset the camera")
    caption(player,"%d triangles      /      %d bones      /      %d clips      /      %d DDS"%[a.triangles,a.joints.size(),preview.labels.size(),a.images.size()],Rect2(19,375,558,29),16,Dim,true)
    var clips=preview.labels
    choice(player,"clip",clips if clips else ["Static model"],preview.clip_index,Rect2(18,412,238,37),play_clip,"Preview a source animation").disabled=not clips
    button(player,"pause","Play" if preview.paused else "Pause",Rect2(264,412,100,37),pause_clip,"Pause the animation    Space").disabled=not clips
    choice(player,"speed",["0.25×","0.5×","1×","1.5×","2×"],SPEEDS.find(preview.rate),Rect2(372,412,90,37),func(i):preview.rate=SPEEDS[i],"Playback speed in this preview").disabled=not clips
    button(player,"spin","Spin" if preview.facing else "Stop spin",Rect2(470,412,110,37),spin,"Toggle model rotation")
    var seek=HSlider.new()
    seek.step=.1
    seek.editable=not clips.is_empty()
    for mode in ["slider","grabber_area","grabber_area_highlight"]:
        var bar=style(Line if mode=="slider" else Mint,Color.TRANSPARENT,3)
        bar.content_margin_top=3
        bar.content_margin_bottom=3
        seek.add_theme_stylebox_override(mode,bar)
    seek.value_changed.connect(scrub)
    node(player,seek,Rect2(22,460,396,30),"scrub")
    controls.stamp=caption(player,"",Rect2(422,459,157,30),15,Text,true,HORIZONTAL_ALIGNMENT_RIGHT)
    caption(player,"ASSIGNED MODEL",Rect2(19,497,280,24),14,Mint,true)
    var options=[-1,0,1,2,3]
    var names=["Local profile  ·  "+catalog.NAMES[catalog.slot(p)]]
    for item in catalog.NAMES: names.append("Built-in  ·  "+item)
    for k in Obj.keys(host.types):
        var obj=host.types[k]
        if typeof(obj.model)==TYPE_OBJECT and not options.has(obj.model):
            options.append(obj.model)
            names.append(obj.model.path.get_file()+"  ·  "+obj.name)
    choice(player,"model",names,options.find(p.model),Rect2(18,527,373,39),select_model.bind(options),"Use a stock model or link a model already in this map")
    button(player,"import","Import model…",Rect2(400,527,180,39),choose.bind("model"),"Open an M3 or .bwmodel file")
    update_time()

func team(which):
    preview.team=which
    preview.rebuild()
    for i in 3: skin_item(controls[["white","blue","red"][i]],i==which)

func play_clip(i):
    preview.clip_index=i
    controls.clip.select(i)
    preview.play_clip()
    update_time()

func pause_clip():
    if not preview.labels: return
    preview.paused=not preview.paused
    controls.pause.text="Play" if preview.paused else "Pause"

func spin():
    preview.facing=not preview.facing
    controls.spin.text="Spin" if preview.facing else "Stop spin"

func scrub(value):
    if not preview.labels: return
    if not preview.paused: pause_clip()
    var anim=preview.actor.player
    anim.seek(anim.current_animation_length*value*.01,true)
    update_time()

func home():
    preview.heading=-.8
    preview.pitch=.47
    magnify(1.)

func magnify(amount):
    zoom=clampf(amount,.45,3.)
    preview.view.get_camera_3d().size=3.8/zoom
    if controls.has("zoom"): controls.zoom.text="%d%%"%roundi(zoom*100)

func update_time():
    if not preview.labels:
        controls.stamp.text="Static mesh"
        return
    var anim=preview.actor.player
    var t=anim.current_animation_position
    var duration=anim.current_animation_length
    controls.scrub.set_value_no_signal(t/maxf(duration,.001)*100.)
    controls.stamp.text="%.2f  /  %.2f s"%[t,duration]

func _process(_dt):
    if preview.actor: update_time()

func tab(animations):
    if animations: sheet.release()
    motion=animations
    if controls.has("tools") and not sheet.visible: close_tools()
    skin_item(controls.motion,motion)
    skin_item(controls.textures,not motion)
    empty(inspector)
    if motion: bindings()
    else: textures()

func bindings():
    var a=asset()
    caption(inspector,"Action",Rect2(20,5,133,31),16,Dim,true)
    caption(inspector,"Animation clip",Rect2(163,5,219,31),16,Dim,true)
    for i in Model.ROLES.size():
        var role=Model.ROLES[i]
        var label=ACTIONS[i]
        if i>=4:
            var power=host.types[host.selected].slots[i-4]
            label+="  ·  "+(host.book[power].name if power else "Ability")
        var y=41+41*i
        var explicit=a.routes.get(role,"")
        var current=preview.actor.action_clip(role)
        var names=["Auto  ·  "+(current if current and not explicit else "None" if not explicit else "Default")]+preview.labels
        caption(inspector,label,Rect2(20,y,137,34),16,Mint if explicit else Text,true)
        choice(inspector,"route"+role,names,preview.labels.find(explicit)+1,Rect2(163,y,237,34),bind_clip.bind(role),"Select an authored clip or use automatic matching").disabled=not preview.labels
    button(inspector,"automatic","Reset to automatic",Rect2(20,336,180,35),automatic,"Clear all manual bindings").disabled=not a.routes
    caption(inspector,"%d assigned"%a.routes.size(),Rect2(207,338,193,31),15,Dim,false,HORIZONTAL_ALIGNMENT_RIGHT)

func bind_clip(index,role):
    var next=asset().routes.duplicate()
    if index: next[role]=String(preview.labels[index-1])
    else: next.erase(role)
    if not change(next,asset().paint):
        tab(true)
        return
    var clip=preview.actor.action_clip(role)
    if clip: play_clip(preview.labels.find(clip))

func automatic(): change({},asset().paint)

func textures():
    var a=asset()
    var keys=Tools.layers(a)
    if layer not in keys: layer=keys[0] if keys else ""
    if not layer:
        sheet.release()
        caption(inspector,"No material layers",Rect2(20,6,370,39))
        return
    var y=9
    for i in range(mini(keys.size(),4)):
        var key=keys[i]
        var x=19+i*97
        var row=button(inspector,"layer"+str(i),"",Rect2(x,y,89,85),pick.bind(key),key,layer==key)
        sample(row,key,Rect2(19,6,51,51),false)
        caption(row,Tools.channels(a,key).front(),Rect2(1,57,87,25),14,Mint if layer==key else Text,true,HORIZONTAL_ALIGNMENT_CENTER)
    choice(inspector,"file",keys,keys.find(layer),Rect2(19,103,381,36),pick_index.bind(keys),"All texture references, including additional materials")
    var image=a.images[layer]
    sample(inspector,layer,Rect2(20,150,151,151),alpha)
    var info=Tools.channels(a,layer)
    caption(inspector," + ".join(info),Rect2(188,148,212,26),18,Text,true)
    var compressed=Model.TextureReader.FOURCC.find_key(image.get_format())
    var desc="%d × %d   ·   %s"%[image.get_width(),image.get_height(),compressed if compressed else "RGBA8"]
    caption(inspector,desc,Rect2(188,175,212,24),15,Dim)
    button(inspector,"rgb","RGB",Rect2(188,209,96,35),channel.bind(false),"Display color values without transparency",not alpha)
    button(inspector,"alpha","Alpha",Rect2(291,209,109,35),channel.bind(true),"Inspect the alpha channel as grayscale",alpha)
    button(inspector,"dds","Replace DDS…",Rect2(188,254,212,39),choose.bind("dds"),"Bind new pixels to the same M3 reference")
    button(inspector,"inspect","Back to 3D" if sheet.visible else "Inspect DDS",Rect2(20,264,151,37),inspect,"Expand this texture. Drag to pan and scroll to zoom.",sheet.visible)
    if sheet.visible:
        sheet.inspect(a,layer,alpha)
        sheet.move_to_front()
        inspection_controls()
    caption(inspector,"HULL FINISH",Rect2(20,308,156,25),14,Mint,true)
    caption(inspector,Model.FINISHES[a.paint],Rect2(188,308,212,25),15,Dim,true,HORIZONTAL_ALIGNMENT_RIGHT)
    for i in Model.COLORS.size():
        var swatch=button(inspector,"finish"+str(i),"",Rect2(20+64*i,338,59,34),finish_color.bind(i),Model.FINISHES[i]+"    •    Preserve team paint",a.paint==i)
        var fill=ColorRect.new()
        fill.color=Color(Model.COLORS[i])
        fill.mouse_filter=MOUSE_FILTER_IGNORE
        node(swatch,fill,Rect2(6,6,47,22))
        if a.paint==i: caption(swatch,"✓",Rect2(0,0,59,33),20,Ink,true,HORIZONTAL_ALIGNMENT_CENTER)

func sample(parent,key,rect,mask):
    var item=picture(parent,asset().images[key],rect)
    item.stretch_mode=TextureRect.STRETCH_KEEP_ASPECT_CENTERED
    item.texture_filter=CanvasItem.TEXTURE_FILTER_NEAREST
    item.material=ShaderMaterial.new()
    item.material.shader=CHANNEL
    item.material.set_shader_parameter("alpha_channel",mask)

func close_tools():
    var old=controls.tools
    empty(old)
    controls.erase("tools")
    remove_child(old)
    old.queue_free()

func inspection_controls():
    # Draw these last so the magnified texture stays behind its own controls.
    if controls.has("tools"): close_tools()
    var bar=node(self,Control.new(),Rect2(343,160,542,32),"tools")
    bar.mouse_filter=MOUSE_FILTER_IGNORE
    button(bar,"uv","UVs",Rect2(0,0,65,31),toggle_uv,"Show the first UV set of the surfaces using this texture",sheet.overlay)
    button(bar,"focus","Fit UVs",Rect2(72,0,91,31),sheet.fit.bind(true),"Zoom to the texture region used by the mesh")
    button(bar,"whole","Full DDS",Rect2(170,0,96,31),sheet.fit.bind(false))
    button(bar,"to3d","Back to 3D",Rect2(428,0,114,31),inspect,"Return to the model    Esc")
    if not sheet.complete: report("UV overlay limited to 40,000 edges. Fit uses the entire mesh.",Gold)

func toggle_uv():
    sheet.overlay=not sheet.overlay
    sheet.wires.queue_redraw()
    skin_item(controls.uv,sheet.overlay)

func inspect():
    if sheet.visible:
        sheet.release()
        report(HELP)
    else:
        sheet.inspect(asset(),layer,alpha)
        report("Drag to pan. Scroll to zoom. Gold circles show vertices sampling a single texel.")
    tab(false)

func pick_index(i,keys): pick(keys[i])

func pick(key):
    layer=key
    tab(false)

func channel(mask):
    alpha=mask
    tab(false)

func finish_color(i):
    if i!=asset().paint: change(asset().routes,i)

func scope_panel():
    empty(scope)
    var ids=links()
    if ids.size()<2: all_users=false
    var users=[]
    for id in ids: users.append(host.types[id].name)
    caption(scope,"APPLY CHANGES TO",Rect2(20,6,255,27),14,Mint,true)
    button(scope,"restore","Restore",Rect2(300,5,100,29),restore,"Restore the appearance from when you opened this panel")
    button(scope,"one","This type",Rect2(20,42,180,35),target.bind(false),"Only "+host.types[host.selected].name,not all_users)
    button(scope,"all","All linked (%d)"%ids.size(),Rect2(207,42,193,35),target.bind(true),"Edit all types using the same model",all_users).disabled=ids.size()<2
    var text=", ".join(users)
    var note=caption(scope,text,Rect2(20,84,380,40),15,Gold if all_users else Dim)
    note.mouse_filter=MOUSE_FILTER_PASS
    note.tooltip_text=text

func target(all):
    all_users=all
    scope_panel()

func destinations(): return links() if all_users else [host.selected]

func restore():
    var copy=host.types.duplicate(true)
    for id in destinations():
        for key in ["model","scale","turns"]: copy[id][key]=original[id][key]
    publish(copy,"Restored the starting appearance.")

func select_model(i,options):
    if not assign(options[i]):
        controls.model.select(options.find(host.types[host.selected].model))

# Freeze a device profile's geometry and adjustment when making the first map-specific change.
func assign(model,editing=false):
    var copy=host.types.duplicate(true)
    var ids=destinations()
    for id in ids:
        var p=copy[id]
        if editing and typeof(p.model)==TYPE_INT and p.model==-1:
            var pref=catalog.profile.get(catalog.NAMES[catalog.slot(p)],{})
            p.scale=roundi(p.scale*pref.get("scale",1.))
            if p.scale<25 or p.scale>300:
                report("Adjust "+p.name+"’s scale in F4 before embedding its local model.",Red)
                return false
            p.turns=posmod(p.turns+int(pref.get("turns",0)),4)
        p.model=model
    return publish(copy,"Updated "+host.types[host.selected].name+"." if ids.size()==1 else "Updated %d linked types."%ids.size())

func publish(copy,msg):
    var error=Obj.problem(copy,host.book)
    if error:
        report(error,Red)
        return false
    host.types=copy
    refresh()
    report(msg+"   Apply to keep the changes.",Mint)
    return true

func accept(result,editing):
    if result.has("error"):
        report(result.error,Red)
        return false
    return assign(result.model,editing)

func change(routes,paint):
    var bundle=Tools.bake(asset())
    if bundle.has("error"):
        report(bundle.error,Red)
        return false
    return accept(Tools.variant(bundle.model,routes,paint),true)

func copy_asset():
    var source=Tools.bake(asset())
    if source.has("error"):
        report(source.error,Red)
        return
    clipboard=source.model
    controls.paste.disabled=false
    report("Copied "+clipboard.path+". Paste to link it to another type or another map.",Mint)

func paste_asset():
    if clipboard: assign(clipboard)

func dropped(files):
    if busy() or not files: return
    for file in files:
        if file.get_extension().to_lower() in ["m3","bwmodel"]:
            accept(Tools.load_file(file),false)
            return
    if files.size()!=1 or files[0].get_extension().to_lower()!="dds" or motion or not layer:
        report("Choose a texture layer and drop one DDS, or drop a model.",Red)
        return
    var file=FileAccess.open(files[0],FileAccess.READ)
    if not file or not file.get_length() or file.get_length()>Model.PACK_LIMIT:
        report("Cannot open this DDS. Check the file and the 32 MiB limit.",Red)
        return
    var bundle=Tools.bake(asset())
    if bundle.has("error"):
        report(bundle.error,Red)
        return
    accept(Tools.replace(bundle.model,layer,file.get_buffer(file.get_length())),true)

func choose(which):
    if not file_dialog:
        file_dialog=FileDialog.new()
        file_dialog.access=FileDialog.ACCESS_FILESYSTEM
        file_dialog.current_dir=host.ed.path.get_base_dir() if host.ed.path else OS.get_user_data_dir()
        file_dialog.file_selected.connect(file_chosen)
        add_child(file_dialog)
    operation=which
    var writing=which in ["bwmodel","zip"]
    file_dialog.file_mode=FileDialog.FILE_MODE_SAVE_FILE if writing else FileDialog.FILE_MODE_OPEN_FILE
    file_dialog.title={"model":"Open M3 or portable model","dds":"Replace "+layer,"bwmodel":"Save portable model","zip":"Export raw M3 and textures"}[which]
    file_dialog.filters=PackedStringArray(["*.m3,*.bwmodel ; Models"] if which=="model" else ["*."+which+" ; "+which.to_upper()])
    file_dialog.current_file=host.types[host.selected].name.validate_filename()+"."+which if writing else ""
    file_dialog.popup_centered_ratio(.76)

func file_chosen(path):
    if operation in ["dds","model"]:
        if operation=="dds" and path.get_extension().to_lower()!="dds":
            report("Select a DDS file.",Red)
        elif operation=="model": accept(Tools.load_file(path),false)
        else: dropped([path])
        return
    if path.get_extension().to_lower()!=operation: path+="."+operation
    var error=Tools.sources(path,asset()) if operation=="zip" else Tools.save(path,asset())
    if error: report(error,Red)
    else: report("Exported "+path.get_file(),Mint)

func _draw():
    draw_rect(Rect2(0,0,1366,768),Color("061521"))
    for r in [Rect2(17,15,1332,68),Rect2(17,94,288,588),Rect2(318,94,598,588),Rect2(929,94,420,588),Rect2(17,691,1332,57)]:
        draw_style_box(style(Card,Line,12),r)
    var center=Vector2(50,49)
    draw_circle(center,20,Pick)
    var pts=PackedVector2Array()
    for i in 7:
        var v=center+Vector2.from_angle(i*PI/3.-PI*.5)*13
        pts.append(v)
        if i%2: draw_line(center,v,Mint,2.,true)
    draw_polyline(pts,Mint,2.,true)
    draw_style_box(style(Color("071b29"),Line,8),VIEW)
    for y in 12:
        for x in 23:
            draw_circle(Vector2(353+x*24,174+y*24),1.,Color("224353"))
    var at=Vector2(617,366)
    for radius in [157.,196.,222.]:
        var loop=PackedVector2Array()
        for i in 101:
            var dir=Vector2.from_angle(TAU*i/100.)
            loop.append(at+dir*Vector2(radius,radius*.34))
        draw_polyline(loop,Color("1e4553"),1.3,true)
    draw_line(Vector2(949,536),Vector2(1328,536),Line,1.)
    draw_line(Vector2(36,653),Vector2(285,653),Line,5.)
    if host and host.types:
        var used=Tools.usage(host.types)/float(Model.PACK_LIMIT)
        if used>0: draw_line(Vector2(36,653),Vector2(36+maxf(2.,249*used),653),Mint if used<.9 else Gold,5.)
