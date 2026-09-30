#version 450
layout(location = 0) in vec4 pos;
layout(location = 1) in vec4 col;
layout(location = 0) out vec4 vc;
layout(location = 1) flat out vec4 vf;
void main() { gl_Position = pos; vc = col * (1.0 / 256.0); vf = vc; }
