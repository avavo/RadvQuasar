#version 450
layout(location=0) in vec4 payload;
layout(location=0) out vec4 color;
void main() { color=payload; }
