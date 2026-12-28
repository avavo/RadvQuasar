#version 450
layout(push_constant) uniform PC { vec4 vertex; vec4 fragment; vec4 spare0; vec4 spare1; } pc;
void main() {
    vec2 p[3] = vec2[3](vec2(-0.35,-0.6), vec2(0.35,-0.6), vec2(0.0,0.6));
    gl_Position = vec4(p[gl_VertexIndex] + vec2(pc.vertex.x, 0.0), 0.5, 1.0);
}
