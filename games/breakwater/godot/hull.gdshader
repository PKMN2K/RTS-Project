shader_type spatial;
render_mode cull_disabled, specular_schlick_ggx;

uniform sampler2D diffuse : source_color, filter_linear, repeat_enable;
uniform sampler2D specular_map : filter_linear, repeat_enable;
uniform sampler2D emissive : source_color, filter_linear, repeat_enable;
uniform sampler2D normal_map : filter_linear, repeat_enable;
uniform vec4 team : source_color;
uniform vec4 finish : source_color = vec4(1.0);
uniform bool has_emission;
uniform bool has_specular;
uniform bool has_normal;
uniform bool normal_bc5;
uniform bool team_mask;
uniform bool tinted;

void fragment() {
    vec4 base=texture(diffuse,UV);
    vec3 pigment=team_mask ? mix(team.rgb,vec3(1.0),base.a) : vec3(1.0);
    ALBEDO=base.rgb*pigment*mix(finish.rgb,vec3(1.0),team_mask ? 1.0-base.a : 0.0)*(tinted ? COLOR.rgb : vec3(1.0));
    float strength=has_specular ? texture(specular_map,UV).r : 0.04;
    ROUGHNESS=clamp(1.0-strength,0.15,1.0);
    SPECULAR=strength;
    if (has_emission) {
        EMISSION=texture(emissive,UV).rgb*mix(pigment,vec3(1.0),0.42);
    }
    if (has_normal) {
        vec4 packed_n=texture(normal_map,UV);
        vec2 xy=normal_bc5 ? packed_n.rg : packed_n.ag;
        NORMAL_MAP=vec3(xy,1.0);
    }
}
