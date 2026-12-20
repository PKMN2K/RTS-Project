shader_type spatial;
render_mode cull_disabled, specular_disabled;
varying vec2 world;
float hash(vec2 v) {
    return fract(sin(dot(v,vec2(171.31,93.79)))*18734.31);
}
float noise(vec2 v) {
    vec2 i=floor(v);
    vec2 f=fract(v);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
void vertex() {world=VERTEX.xz;}
void fragment() {
    vec2 p=world;
    float organic=noise(p*.68)*.52+noise(p*2.6)*.29+noise(p*6.2)*.19;
    float grain=hash(floor(p*10.));
    vec3 grass=mix(vec3(.091,.435,.272),vec3(.685,.84,.377),floor((.50*organic+.50*noise(p*.23))*8.)/8.);
    float road=abs(p.y-.52*sin(p.x*.45))-.9;
    float sidetrack=abs(abs(p.y)-6.*cos(p.x*.105))-.67;
    sidetrack=max(sidetrack,abs(p.x)-14.);
    float base=length(vec2(abs(p.x)-16.,p.y)*vec2(.74,.92))-3.8;
    float relay=length(p)-3.55;
    float path=min(min(road,sidetrack),min(base,relay));
    float track=1.-smoothstep(-.4,.5,path+1.92*(organic-.53));
    float rim=1.-smoothstep(-.14,.56,abs(road+.35));
    vec3 earth=mix(vec3(.663,.464,.268),vec3(.968,.835,.59),organic+.12*rim);
    vec3 result=mix(grass,earth,track)+vec3(.035*(grain-.5));
    ALBEDO=result;
    ROUGHNESS=1.;
}
