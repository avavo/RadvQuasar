#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2DArray t;
layout(location = 0) out vec4 o;
void main() {
    vec2 uv = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw + pc.b.xy;
    o = textureLod(t, vec3(uv, pc.c.x), pc.b.z);
}
