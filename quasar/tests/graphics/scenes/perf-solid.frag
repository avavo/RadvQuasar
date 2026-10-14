#version 450
layout(push_constant) uniform PC { vec4 color; vec4 b; vec4 c; vec4 d; } pc;
layout(location=0) out vec4 color;
void main() { color = pc.color; }
