#version 450
layout(push_constant) uniform PC { vec4 vertex; vec4 fragment; vec4 spare0; vec4 spare1; } pc;
layout(location=0) out vec4 color;
void main() { color = pc.fragment; }
