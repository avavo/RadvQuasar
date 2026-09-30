#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
layout(location = 2) out vec4 o2;
layout(location = 3) out vec4 o3;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy) + uvec2(pc.a.xy);
    vec2 f = vec2(p);
    o0 = vec4(float(p.x & 15u), float(p.y & 15u), float((p.x ^ p.y) & 15u),
              float((p.x + p.y) & 15u) + 0.5) * (1.0 / 16.0);
    o1 = vec4(f.x * 0.25, f.y * 0.5, -1.5, 1000.0);
    o2 = vec4(f.x * f.y + 0.125, 0.0, 0.0, 1.0);
    o3 = vec4(float(p.x & 15u), float(p.y & 15u), 0.0, 1.0) * (1.0 / 16.0);
}
