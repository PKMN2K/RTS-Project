extends RefCounted
## Match overlay. Orders go to the host even when the range preview looks valid.
const G=preload("res://armory.gd")
const Fx=preload("res://combat_fx.gd")

static func card(h,u):
    var g=h.game
    h.card(Rect2(259,555,582,64))
    h.label(h.short(u.spec.name,116,16),Vector2(274,578),16,h.WHITE)
    h.box(Rect2(274,586,112,5),h.INK,2)
    var max_energy=u.spec.energy
    if u.energy: h.box(Rect2(274,586,112.*u.energy/max_energy,5),h.CYAN,2)
    h.label("%d / %d energy"%[u.energy,max_energy],Vector2(274,607),13,h.SUB,false)
    for i in 3:
        var id=u.spec.slots[i]
        var rect=Rect2(400+i*145,563,137,48)
        if not id:
            h.box(rect,h.INK,6)
            h.label("—",rect.get_center()+Vector2(0,4),14,h.GRAY,true,.5)
            continue
        var a=g.active_map.book[id]
        var key="cast"+str(i)
        h.boxes[key]=rect
        var focus=rect.has_point(h.pos)
        var hot=g.mode==G.CAST and g.cast_slot==i
        var c=G.hue(a)
        var enabled=not (u.cooldown[i] or u.frozen or u.energy<a.cost)
        h.box(rect,Color("14505a") if hot else h.MID if enabled else h.INK,6,c if focus or hot else h.BORDER)
        var p=rect.position
        Fx.glyph(h,p+Vector2(16,23),a,c if enabled else h.GRAY)
        h.label(h.short(a.name,100,15),p+Vector2(31,19),15,h.WHITE if enabled else h.SUB)
        h.keycap(G.KEYS[i],p+Vector2(119,33),hot or focus)
        var status="%.1f s"%(u.cooldown[i]*.1) if u.cooldown[i] else "%d energy"%a.cost
        h.label(status,p+Vector2(32,38),13,c if enabled else h.GOLD,false)
        if focus: h.hint=a.name+"    •    "+G.summary(a)+"    •    "+G.AIMS[a.aim]

static func ring(h,p,r,c):
    var loop=PackedVector2Array()
    for i in 65:
        var v=Vector2.from_angle(i*TAU/64.)*r
        loop.append(h.game.screen(p+Vector3(v.x,0,v.y)))
    h.draw_polyline(loop,Color(h.INK,.55),4,true)
    h.draw_polyline(loop,c,2,true)

static func target(h):
    var g=h.game
    var u=g.units.get(g.source_id)
    if not u: return ""
    var a=g.active_map.book[u.spec.slots[g.cast_slot]]
    var origin=Vector3(u.goal.x,.15,u.goal.z)
    var p=g.ground(g.world(h.pos))
    var aim="Choose an area"
    if a.aim==G.UNIT:
        aim="Choose an ally" if a.effect in G.ALLIES else "Choose an enemy"
        if g.units.has(g.hover): p=g.units[g.hover].goal
    var in_range=Vector2(origin.x-p.x,origin.z-p.z).length()<=a.reach*.01
    var c=G.hue(a) if in_range else h.RED
    ring(h,origin,a.reach*.01,Color(G.hue(a),.86))
    if not h.covered(h.pos):
        h.draw_dashed_line(g.screen(u.goal),g.screen(p),c,2,7)
        ring(h,p,maxf(.55,a.blast*.01),c)
    return a.name+"   •   "+(aim if in_range else "Out of range")+"   •   Esc to cancel"

static func paint(h):
    var g=h.game
    var scale=1366./g.cam.size
    for u in g.units.values():
        var p=g.screen(u.position+Vector3.UP*(.5 if u.kind else 1.25))
        var r=scale*(1.1 if u.kind else 2.25)
        if u.shield:
            h.draw_circle(p,r,Color("59eaff33"))
            h.draw_arc(p,r,0,TAU,48,h.CYAN,1.75,true)
            h.box(Rect2(p.x-19,p.y+r-8,38,18),h.INK,5)
            h.label(u.shield,p+Vector2(0,r+5),13,h.CYAN,true,.5)
        if u.frozen:
            for i in 3:
                var offset=Vector2.from_angle(PI*i/3.)*r
                h.line(p-offset,p+offset,Color("ccefff"),2)
        if u.boosted:
            for i in [-1,1]:
                var dir=Vector2(cos(u.aim),-sin(u.aim)*.73)
                var end=p-dir*r*.5+dir.orthogonal()*i*r*.28
                Fx.glow(h,end,end-dir*r*(.7+.3*sin(g.elapsed*27)),Color("bcf268"),.65)
        if u.structure and u.uid in g.picked: ring(h,u.position,1.5 if u.kind else 2.35,h.CYAN)
    for f in g.flights:
        var a=f[2]
        var age=f[3]
        var dur=f[4]*.1
        var c=G.hue(a,f[7])
        var dest=g.screen(f[1])
        if age<maxf(.14,dur):
            Fx.trace(h,g.screen(f[0]),dest,age/maxf(.14,dur),a,c,scale*a.get("curve",280)*.01)
        if age>=dur: Fx.pulse(h,dest,a.blast*.01*scale,(age-dur)/.29,c,0)
    for f in g.spells:
        var a=f[4]
        var c=G.hue(a)
        var t=f[3]/.66
        if a.blast: Fx.pulse(h,g.screen(f[1]),a.blast*.01*scale,t,c,a.effect)
        for p in f[2]:
            if a.effect==1 and t<.65: Fx.lightning(h,g.screen(f[0]),g.screen(p),c,t)
            Fx.pulse(h,g.screen(p),scale,t,c,a.effect)
