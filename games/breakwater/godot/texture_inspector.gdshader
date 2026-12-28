shader_type canvas_item;
render_mode unshaded;
uniform bool alpha_channel = false;

void fragment() {
    vec4 tex = texture(TEXTURE, UV);
    COLOR = vec4(alpha_channel ? vec3(tex.a) : tex.rgb, 1.0);
}
