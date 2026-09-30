#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(p * 2.0 - 1.0, pc.d.x, 1.0);
}
