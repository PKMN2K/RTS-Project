extends Control
## Native, keyboard-focusable controls on the same logical canvas as the map editor.
const Paint=preload("res://editor_panel.gd")
const Regular=preload("res://fonts/Barlow-Medium.ttf")
const Bold=preload("res://fonts/Barlow-Bold.ttf")
const Text=Paint.Text
const Dim=Paint.Dim
const Line=Paint.Line
const Ink=Paint.Ink
const Mint=Paint.Bright
const Gold=Paint.Amber
const Red=Paint.Red
const Tile=Color("153344")
const Pick=Color("14505a")
const Card=Color("0d2433")
var controls={}
var notice
var resting=""

func style(fill,edge,rounding=6):
    var s=StyleBoxFlat.new()
    s.bg_color=fill
    s.set_corner_radius_all(rounding)
    if edge.a:
        s.border_color=edge
        s.set_border_width_all(1)
    s.content_margin_left=8
    s.content_margin_right=8
    return s

func theme_setup():
    set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    mouse_filter=MOUSE_FILTER_STOP
    theme=Theme.new()
    theme.default_font=Regular
    theme.default_font_size=16

func node(parent,item,area,key=""):
    parent.add_child(item)
    item.position=area.position
    item.size=area.size
    if key: controls[key]=item
    return item

func caption(parent,message,area,sz=16,color=Text,bold=false,align=HORIZONTAL_ALIGNMENT_LEFT):
    var c=Label.new()
    c.add_theme_font_override("font",Bold if bold else Regular)
    c.add_theme_font_size_override("font_size",sz)
    c.add_theme_color_override("font_color",color)
    c.vertical_alignment=VERTICAL_ALIGNMENT_CENTER
    c.horizontal_alignment=align
    c.clip_text=true
    c.text_overrun_behavior=TextServer.OVERRUN_TRIM_ELLIPSIS
    c.mouse_filter=MOUSE_FILTER_IGNORE
    c.text=message
    return node(parent,c,area)

func tip(item,message):
    if not message: return
    item.tooltip_text=message
    item.mouse_entered.connect(func(): report(message,Dim,false))
    item.mouse_exited.connect(func(): report(resting,Dim,false))

func report(message,color=Dim,remember=true):
    if remember: resting=message
    if notice:
        notice.text=message
        notice.add_theme_color_override("font_color",color)

func skin_item(b,on=false,primary=false):
    var fill=Mint if primary else Pick if on else Tile
    var color=Ink if primary else Mint if on else Text
    for mode in ["normal","hover","pressed","disabled","focus"]:
        var hot=mode=="hover" or mode=="pressed"
        var edge=Mint if hot or on or primary else Line
        var surface=style(fill.lightened(.13) if hot else fill,edge)
        if mode=="focus": surface=style(Color.TRANSPARENT,Color("78ddfa"))
        if mode=="disabled": surface=style(Ink,Line)
        b.add_theme_stylebox_override(mode,surface)
        b.add_theme_color_override("font_"+mode+"_color",Dim if mode=="disabled" else color)
    b.add_theme_color_override("font_color",color)
    b.add_theme_font_override("font",Bold)
    b.add_theme_font_size_override("font_size",16)
    b.mouse_default_cursor_shape=CURSOR_POINTING_HAND
    b.focus_mode=FOCUS_ALL

func button(parent,key,title,area,action,hint="",on=false,primary=false):
    var b=Button.new()
    skin_item(b,on,primary)
    b.text=title
    b.clip_text=true
    b.pressed.connect(action)
    tip(b,hint)
    return node(parent,b,area,key)

func entry(parent,key,value,area,hint=""):
    var e=LineEdit.new()
    e.text=value
    e.caret_blink=true
    e.select_all_on_focus=true
    e.add_theme_color_override("font_color",Text)
    e.add_theme_color_override("caret_color",Mint)
    e.add_theme_color_override("selection_color",Color("257070"))
    e.add_theme_font_size_override("font_size",17)
    e.add_theme_stylebox_override("normal",style(Ink,Line))
    e.add_theme_stylebox_override("focus",style(Color.TRANSPARENT,Mint))
    e.text_submitted.connect(func(_t): e.release_focus())
    tip(e,hint)
    return node(parent,e,area,key)

func choice(parent,key,labels,index,area,action,hint=""):
    var c=OptionButton.new()
    skin_item(c)
    c.fit_to_longest_item=false
    c.clip_text=true
    c.alignment=HORIZONTAL_ALIGNMENT_LEFT
    c.get_popup().add_theme_font_override("font",Regular)
    c.get_popup().add_theme_font_size_override("font_size",17)
    for s in labels: c.add_item(s)
    c.select(index)
    c.item_selected.connect(action)
    tip(c,hint)
    return node(parent,c,area,key)

# Rebuild a subtree when its schema changes, never on ordinary field input.
func empty(parent):
    for k in controls.keys():
        if not is_instance_valid(controls[k]) or parent.is_ancestor_of(controls[k]): controls.erase(k)
    for child in parent.get_children():
        parent.remove_child(child)
        child.queue_free()
