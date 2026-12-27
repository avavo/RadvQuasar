#version 460
layout(location=0) flat in uint value;
layout(location=0) out vec4 color;
void main() { color = vec4(float(value + 1u) * (15.0 / 255.0), 0, 0, 1); }
