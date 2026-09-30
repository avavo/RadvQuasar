#version 450
layout(location = 0) out vec4 o;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    o = vec4(float(p.x & 31u), float(p.y & 31u), float((p.x + p.y) & 15u) * 2.0,
             float((p.x ^ p.y) & 15u) * 2.0 + 1.0) * (1.0 / 32.0);
}
