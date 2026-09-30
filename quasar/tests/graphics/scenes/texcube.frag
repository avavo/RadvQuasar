#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform samplerCube t;
layout(location = 0) out vec4 o;
void main() {
    vec2 l = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw * 2.0 - 1.0;
    o = texture(t, pc.b.xyz + pc.c.xyz * l.x + pc.d.yzw * l.y);
}
