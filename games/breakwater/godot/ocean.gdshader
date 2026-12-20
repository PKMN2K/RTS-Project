shader_type spatial;
render_mode unshaded, cull_disabled;
varying vec2 world;
void vertex(){
    world=VERTEX.xz;
}
float rnd(vec2 p) {
    return fract(sin(dot(p,vec2(23.3,71.7)))*4375.13);
}
void fragment(){
    vec2 p=world;
    float t=TIME;
    float d=length(p*vec2(.58,1.));
    float ramp=smoothstep(9.,21.,d+.78*sin(.68*p.x+1.9*p.y+.5*t)+.53*sin(1.18*p.y-.82*p.x));
    vec3 water=mix(vec3(.21,.804,.761),vec3(.027,.36,.53),ramp);
    float w=1.8*sin(.37*p.x+p.y*.6+.33*t)+sin(.92*p.y+.81*p.x+.43*t);
    water+=floor(w*2.)*vec3(.003,.006,.006);
    vec2 grid=vec2(p.x*.64+.32*t,p.y*3.7+sin(p.x*.78+t*.44)*.28);
    float f=rnd(floor(grid));
    float shine=smoothstep(.91,.98,f)*smoothstep(.38,.88,sin(7.*f+1.65*t+2.*floor(grid.x)))*step(length((fract(grid)-.5)*vec2(1.1,3.5)),.42);
    water+=vec3(.43,.4,.38)*shine;
    ALBEDO=water;
}
