extends RefCounted
## The inspector and match use the same projectile silhouettes, flight curves and power glyphs.
const G=preload("res://armory.gd")

static func arc_point(start,to,k,style,height):
    var p=start.lerp(to,k)
    if style in [1,2]: p.y-=height*4.*k*(1.-k)
    if style==3: p.y-=height*.38*sin(k*PI)*sin(k*TAU)
    return p

static func glow(h,a,b,c,r=1.):
    h.draw_line(a,b,Color(c,.18*c.a),10*r,true)
    h.draw_line(a,b,c,4*r,true)
    h.draw_line(a,b,Color(Color.WHITE,c.a),1.45*r,true)

static func trace(h,a,b,t,item,c,height):
    var weight=item.get("width",100)*.01
    if not item.shot:
        glow(h,a,b,Color(c,1.-t*.9),(1.6-.55*t)*weight)
        return
    var head=arc_point(a,b,t,item.shot,height)
    var last=head
    var span=[0.,.19,.1,.28][item.shot]*item.get("tail",100)*.01
    var v=(head-arc_point(a,b,t-.035,item.shot,height)).normalized()
    for i in range(1,9):
        var p=arc_point(a,b,maxf(0,t-i*span/8.),item.shot,height)
        h.draw_line(last,p,Color(c,1.-i*.11),(7.-i*.7)*weight,true)
        last=p
    h.draw_circle(head,10*weight,Color(c,.23))
    h.draw_circle(head,5*weight,c)
    h.draw_circle(head,3*weight,Color.WHITE)
    if item.shot==1: glow(h,head-v*12,head,c,weight)
    if item.shot==3 and v.length_squared()>.5:
        v*=weight
        var d=v.orthogonal()
        h.draw_colored_polygon(PackedVector2Array([head+v*11,head-5*v+5*d,head-3*v,head-5*v-5*d]),Color.WHITE)

static func lightning(h,a,b,c,age):
    var normal=(b-a).normalized().orthogonal()
    var last=a
    for j in range(1,13):
        var p=a.lerp(b,j/12.)
        if j<12: p+=normal*8*sin(j*41+floor(age*12)*3.)
        glow(h,last,p,c,.94)
        last=p

static func pulse(h,p,r,t,c,fx):
    var col=Color(c,1.-t)
    var radius=maxf(r,18.)*(1.-pow(1.-t,3.) if fx!=6 else .15+.85*(1.-t))
    h.draw_circle(p,radius,Color(c,.18*col.a))
    h.draw_arc(p,radius,0,TAU,56,col,2.5,true)
    for i in 8:
        var d=Vector2.from_angle(i*TAU/8.+t*.35)
        h.draw_line(p+d*radius*.77,p+d*radius,col,2.5,true)
    if fx==2:
        h.draw_line(p-Vector2(10,0),p+Vector2(10,0),col,5,true)
        h.draw_line(p-Vector2(0,10),p+Vector2(0,10),col,5,true)

static func glyph(h,p,item,c):
    var k=item.effect
    if not k:
        if item.shot==2: h.draw_arc(p+Vector2(0,4),10,PI,TAU,16,c,2.5,true)
        else:
            h.draw_line(p+Vector2(-10,5),p+Vector2(8,-5),c,3,true)
            if item.shot==3: h.draw_line(p+Vector2(-7,9),p+Vector2(11,-1),c,2,true)
        h.draw_circle(p+(Vector2(10,4) if item.shot==2 else Vector2(8,-5)),3,c)
    elif k==1:
        h.draw_colored_polygon(PackedVector2Array([p+Vector2(4,-12),p+Vector2(-8,1),p+Vector2(-1,1),
            p+Vector2(-4,12),p+Vector2(8,-2),p+Vector2(2,-2)]),c)
    elif k==2:
        for d in [Vector2(9,0),Vector2(0,9)]: h.draw_line(p-d,p+d,c,5,true)
    elif k==3:
        var pts=PackedVector2Array()
        for d in [Vector2(0,-10),Vector2(9,-7),Vector2(7,4),Vector2(0,11),Vector2(-7,4),Vector2(-9,-7),Vector2(0,-10)]:
            pts.append(p+d)
        h.draw_polyline(pts,c,2.2,true)
    elif k==4:
        h.draw_arc(p,10,0,TAU,22,c,1.8,true)
        for i in [-3,3]: h.draw_line(p+Vector2(i,-4),p+Vector2(i,4),c,2.5)
    else:
        for i in [-1,1]:
            var d=Vector2.RIGHT*(1 if k==7 else -i if k==6 else i)
            var base=p+Vector2(5*i,0)
            for j in [-1,1]: h.draw_line(base-3*d+Vector2(0,6*j),base+3*d,c,2.6,true)
