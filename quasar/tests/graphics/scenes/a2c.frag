#version 450
layout(location = 0) out vec4 o;
void main() {
    o = vec4(1.0, 0.5, 0.25, float(uint(gl_FragCoord.x) & 63u) * (1.0 / 64.0));
}
