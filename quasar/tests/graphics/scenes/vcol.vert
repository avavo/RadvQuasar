#version 450
layout(location = 0) in vec4 pos;
layout(location = 1) in vec4 col;
layout(location = 0) out vec4 vc;
layout(location = 1) flat out vec4 vf;
void main() { gl_Position = pos; gl_PointSize = 1.0; vc = col; vf = col; }
