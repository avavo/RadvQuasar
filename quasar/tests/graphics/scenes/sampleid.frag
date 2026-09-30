#version 450
layout(location = 0) out vec4 o;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    o = vec4(float(gl_SampleID) * 0.125 + 0.0625, float(p.x & 7u) * 0.125,
             float(p.y & 7u) * 0.125, 1.0);
}
