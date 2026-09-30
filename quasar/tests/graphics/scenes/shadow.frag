#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2DShadow t;
layout(location = 0) out vec4 o;
void main() {
    vec2 l = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw;
    float r = texture(t, vec3(l, 0.25 + l.x * 0.5));
    o = vec4(r, r, r, 1.0);
}
