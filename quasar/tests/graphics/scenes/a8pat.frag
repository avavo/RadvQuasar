#version 450
// Quasar 0.2.3 A8 probe: R and A carry different values, so a colour target that stores the wrong
// component is caught. p(x, y) must match a8_pattern() in vk-a8-probe.c.
layout(location = 0) out vec4 o;
void main() {
    uvec2 q = uvec2(gl_FragCoord.xy);
    uint p = (q.x * 7u + q.y * 13u + (q.x ^ q.y)) & 255u;
    o = vec4(float(255u - p) / 255.0, 0.5, 0.25, float(p) / 255.0);
}
