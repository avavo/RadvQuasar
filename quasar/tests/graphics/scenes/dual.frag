#version 450
layout(location = 0, index = 0) out vec4 o0;
layout(location = 0, index = 1) out vec4 o1;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    o0 = vec4(float((p.y * 3u) & 15u), float((p.x * 5u) & 15u), float((p.x + 2u * p.y) & 15u),
              float((p.x * 3u + p.y) & 15u) + 0.5) * (1.0 / 16.0);
    o1 = vec4(float(p.x & 7u), float(p.y & 7u), float((p.x * p.y) & 7u),
              float((p.x + p.y) & 7u) + 0.5) * (1.0 / 8.0);
}
