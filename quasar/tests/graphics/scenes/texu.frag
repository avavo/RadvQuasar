#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform usampler2D t;
layout(location = 0) out vec4 o;
void main() {
    vec2 l = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw;
    uvec4 v = texture(t, l);
    uvec4 f = (v ^ (v >> 8) ^ (v >> 16) ^ (v >> 24)) & 255u;
    o = vec4(f) * (1.0 / 256.0);
}
