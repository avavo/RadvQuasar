#version 450
layout(location = 0) out vec4 o;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    o = vec4(float((p.y * 3u) & 15u), float((p.x * 5u) & 15u), float((p.x + 2u * p.y) & 15u),
             float((p.x * 3u + p.y) & 15u) + 0.5) * (1.0 / 16.0);
}
