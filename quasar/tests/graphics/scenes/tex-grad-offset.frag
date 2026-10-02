#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2D t;
layout(location = 0) out vec4 o;
void main() {
    vec2 uv = (gl_FragCoord.xy - vec2(3.0, 2.0)) * pc.a.zw;
    vec2 dx = vec2(uv.x * 0.03125 + 0.00390625, uv.y * 0.015625 + 0.001953125);
    vec2 dy = vec2(uv.y * 0.0078125 + 0.0009765625, uv.x * 0.0625 + 0.0078125);
    o = textureGradOffset(t, uv, dx, dy, ivec2(3, 2));
}
