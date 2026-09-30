#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
layout(location = 2) out vec4 o2;
layout(location = 3) out vec4 o3;
layout(location = 4) out vec4 o4;
layout(location = 5) out vec4 o5;
layout(location = 6) out vec4 o6;
layout(location = 7) out vec4 o7;
vec4 pat(uvec2 p, uint i) {
    return vec4(float((p.x + i * 3u) & 15u), float((p.y + i * 5u) & 15u),
                float(i * 2u), float((p.x ^ (p.y + i)) & 15u) + 0.5) * (1.0 / 16.0);
}
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy) + uvec2(pc.a.xy);
    o0 = pat(p, 0u); o1 = pat(p, 1u); o2 = pat(p, 2u); o3 = pat(p, 3u);
    o4 = pat(p, 4u); o5 = pat(p, 5u); o6 = pat(p, 6u); o7 = pat(p, 7u);
}
